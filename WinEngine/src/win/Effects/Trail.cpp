// win/Effects/Trail.cpp
#include <win/Effects/Trail.hpp>
#include <win/Utils/Logger.hpp>
#include <cmath>
#include <algorithm>

namespace win {
namespace Effects {

static const char* s_ribbon3DVert = R"(#version 330
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 2) in float a_size;
uniform mat4 u_mvp;
uniform vec3 u_cameraPos;
uniform float u_time;
out vec4 v_color;
out float v_size;
void main() {
    v_color = a_color;
    v_size = a_size;
    gl_PointSize = a_size;
    gl_Position = u_mvp * vec4(a_position, 1.0);
}
)";

static const char* s_ribbon3DFrag = R"(#version 330
uniform sampler2D u_texture;
uniform float u_time;
uniform float u_glowIntensity;
in vec4 v_color;
in float v_size;
out vec4 fragColor;
void main() {
    vec4 color = v_color;
    float alpha = clamp(v_size / 20.0, 0.2, 1.0);
    color.a *= alpha;
    if (u_glowIntensity > 0.0) {
        color.rgb *= (1.0 + sin(v_size * 0.5) * u_glowIntensity);
    }
    fragColor = color;
}
)";

static const char* s_mesh3DVert = R"(#version 330
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 2) in float a_size;
layout(location = 3) in vec3 a_normal;
uniform mat4 u_mvp;
uniform mat4 u_model;
uniform vec3 u_lightDir;
uniform float u_time;
out vec4 v_color;
out float v_lighting;
void main() {
    vec3 normal = normalize(a_normal);
    v_lighting = max(0.3, dot(normal, normalize(u_lightDir)));
    v_color = a_color;
    gl_PointSize = a_size;
    gl_Position = u_mvp * vec4(a_position, 1.0);
}
)";

static const char* s_mesh3DFrag = R"(#version 330
uniform sampler2D u_texture;
uniform float u_time;
uniform float u_glowIntensity;
in vec4 v_color;
in float v_lighting;
out vec4 fragColor;
void main() {
    vec4 color = v_color;
    color.rgb *= (0.5 + v_lighting * 0.7);
    if (u_glowIntensity > 0.0) {
        color.rgb *= (1.0 + sin(u_time * 5.0) * u_glowIntensity * 0.3);
    }
    fragColor = color;
}
)";

static const char* s_glowVert = R"(#version 120
void main() {
    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
    gl_TexCoord[0] = gl_MultiTexCoord0;
    gl_FrontColor = gl_Color;
}
)";

static const char* s_glowFrag = R"(#version 120
uniform sampler2D u_texture;
uniform float u_glowIntensity;
uniform vec2 u_texelSize;
void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 center = texture2D(u_texture, uv);
    vec4 blur = center * 0.28;
    blur += texture2D(u_texture, uv + vec2(u_texelSize.x * 2.0, 0.0)) * 0.12;
    blur += texture2D(u_texture, uv - vec2(u_texelSize.x * 2.0, 0.0)) * 0.12;
    blur += texture2D(u_texture, uv + vec2(0.0, u_texelSize.y * 2.0)) * 0.12;
    blur += texture2D(u_texture, uv - vec2(0.0, u_texelSize.y * 2.0)) * 0.12;
    blur += texture2D(u_texture, uv + vec2(u_texelSize.x * 3.5,  u_texelSize.y * 3.5)) * 0.06;
    blur += texture2D(u_texture, uv + vec2(-u_texelSize.x * 3.5, u_texelSize.y * 3.5)) * 0.06;
    blur += texture2D(u_texture, uv + vec2(u_texelSize.x * 3.5, -u_texelSize.y * 3.5)) * 0.06;
    blur += texture2D(u_texture, uv + vec2(-u_texelSize.x * 3.5,-u_texelSize.y * 3.5)) * 0.06;
    gl_FragColor = center + blur * u_glowIntensity;
}
)";

Trail::Trail() {
    WIN_LOG_INFO("Trail system created");
}

Trail::~Trail() {
    WIN_LOG_INFO("Trail system destroyed");
}

void Trail::ensureSoftTextures() {
    if (m_softTexturesReady) return;

    // 1. Texture radiale gaussienne douce 64x64 pour orbes/cercles/étincelles
    constexpr unsigned int S = 64;
    sf::Image orbImg({S, S}, sf::Color::Transparent);
    for (unsigned int y = 0; y < S; ++y) {
        for (unsigned int x = 0; x < S; ++x) {
            float dx = (x + 0.5f) / S * 2.f - 1.f;
            float dy = (y + 0.5f) / S * 2.f - 1.f;
            float d = std::sqrt(dx * dx + dy * dy);
            float a = (d >= 1.f) ? 0.f : std::pow(1.f - d, 2.2f);
            uint8_t alpha = static_cast<uint8_t>(std::clamp(a * 255.f, 0.f, 255.f));
            orbImg.setPixel({x, y}, sf::Color(255, 255, 255, alpha));
        }
    }
    (void)m_softOrbTex.loadFromImage(orbImg);
    m_softOrbTex.setSmooth(true);

    // 2. Texture ruban gaussienne transverse (v = 0..1 -> bords doux, centre intense)
    sf::Image beamImg({4, S}, sf::Color::Transparent);
    for (unsigned int y = 0; y < S; ++y) {
        float v = (y + 0.5f) / S * 2.f - 1.f;
        float dist = std::fabs(v);
        float a = std::exp(-dist * dist * 4.5f);
        if (dist > 0.95f) a = 0.f;
        uint8_t alpha = static_cast<uint8_t>(std::clamp(a * 255.f, 0.f, 255.f));
        for (unsigned int x = 0; x < 4; ++x) {
            beamImg.setPixel({x, y}, sf::Color(255, 255, 255, alpha));
        }
    }
    (void)m_softBeamTex.loadFromImage(beamImg);
    m_softBeamTex.setSmooth(true);

    m_softTexturesReady = true;
}

bool Trail::initShadersGL() {
    bool ok = true;
    ok &= m_ribbon3DShader.loadFromMemory(s_ribbon3DVert, s_ribbon3DFrag);
    ok &= m_mesh3DShader.loadFromMemory(s_mesh3DVert, s_mesh3DFrag);
    ok &= m_glowShader.loadFromMemory(s_glowVert, s_glowFrag);
    m_shadersReady = ok;
    return ok;
}

// =========================================================
// CAMÉRA 3D
// =========================================================
void Trail::setCameraPosition(const sf::Vector3f& pos) { m_cameraPosition = pos; }
void Trail::setCameraTarget(const sf::Vector3f& target) { m_cameraTarget = target; }
void Trail::setCameraUp(const sf::Vector3f& up) { m_cameraUp = up; }
void Trail::setFOV(float fov) { m_fov = std::max(10.f, std::min(150.f, fov)); }

sf::Vector3f Trail::getCameraDirection() const {
    sf::Vector3f dir = m_cameraTarget - m_cameraPosition;
    float len = std::sqrt(dir.x*dir.x + dir.y*dir.y + dir.z*dir.z);
    return (len > 0.0001f) ? sf::Vector3f{dir.x/len, dir.y/len, dir.z/len} : sf::Vector3f{0.f, 0.f, 1.f};
}

sf::Vector3f Trail::getCameraRight() const {
    sf::Vector3f dir = getCameraDirection();
    sf::Vector3f up = m_cameraUp;
    sf::Vector3f r{
        up.y * dir.z - up.z * dir.y,
        up.z * dir.x - up.x * dir.z,
        up.x * dir.y - up.y * dir.x
    };
    float len = std::sqrt(r.x*r.x + r.y*r.y + r.z*r.z);
    return (len > 0.0001f) ? sf::Vector3f{r.x/len, r.y/len, r.z/len} : sf::Vector3f{1.f, 0.f, 0.f};
}

sf::Vector3f Trail::getCameraUp() const {
    sf::Vector3f right = getCameraRight();
    sf::Vector3f dir = getCameraDirection();
    return {
        dir.y * right.z - dir.z * right.y,
        dir.z * right.x - dir.x * right.z,
        dir.x * right.y - dir.y * right.x
    };
}

bool Trail::project3D(const sf::Vector3f& worldPos, const sf::View& view,
                      sf::Vector2f& outScreen, float& outScale) const {
    sf::Vector3f fwd = getCameraDirection();
    sf::Vector3f right = getCameraRight();
    sf::Vector3f up = getCameraUp();

    sf::Vector3f rel = worldPos - m_cameraPosition;
    float cx = rel.x * right.x + rel.y * right.y + rel.z * right.z;
    float cy = rel.x * up.x    + rel.y * up.y    + rel.z * up.z;
    float cz = rel.x * fwd.x   + rel.y * fwd.y   + rel.z * fwd.z;
    if (cz <= m_nearPlane) return false;

    float fovRad = m_fov * 3.14159265f / 180.f;
    float focal = (view.getSize().y * 0.5f) / std::tan(fovRad * 0.5f);
    outScale = focal / cz;
    sf::Vector2f center = view.getCenter();
    outScreen = {center.x + cx * outScale, center.y + cy * outScale};
    return true;
}

void Trail::enableGlow(bool enable, float intensity) {
    m_enableGlow = enable;
    m_glowIntensity = std::max(0.f, std::min(2.f, intensity));
}

// =========================================================
// GESTION ÉMETTEURS
// =========================================================
void Trail::addTrail(const std::string& name, TrailRenderType type,
                     const sf::Color& startColor, const sf::Color& endColor,
                     float lifetime, float size, int maxPoints) {
    TrailEmitter emitter;
    emitter.name = name;
    emitter.renderType = type;
    emitter.startColor = startColor;
    emitter.endColor = endColor;
    emitter.lifetime = lifetime;
    emitter.size = size;
    emitter.endSize = 0.f;
    emitter.maxPoints = maxPoints;
    emitter.use3D = (type == TrailRenderType::Ribbon3D ||
                     type == TrailRenderType::Mesh3D ||
                     type == TrailRenderType::Energy3D);
    m_emitters[name] = emitter;
}

void Trail::addTrail3D(const std::string& name, TrailRenderType type,
                       const sf::Color& startColor, const sf::Color& endColor,
                       float lifetime, float size, int maxPoints) {
    addTrail(name, type, startColor, endColor, lifetime, size, maxPoints);
    m_emitters[name].use3D = true;
}

void Trail::removeTrail(const std::string& name) { m_emitters.erase(name); }
TrailEmitter& Trail::getTrail(const std::string& name) { return m_emitters.at(name); }
void Trail::clear() { m_emitters.clear(); }

void Trail::setPosition(const std::string& name, float x, float y) { setPosition(name, {x, y}); }

void Trail::setPosition(const std::string& name, const sf::Vector2f& pos) {
    auto it = m_emitters.find(name);
    if (it == m_emitters.end() || !it->second.active) return;

    auto& emitter = it->second;
    if (!emitter.points.empty()) {
        sf::Vector2f diff = pos - emitter.points.front().position;
        if (diff.x * diff.x + diff.y * diff.y < emitter.minDistance * emitter.minDistance) return;
    }

    TrailPoint pt;
    pt.position = pos;
    pt.lifetime = emitter.lifetime;
    pt.size = emitter.size;
    pt.color = emitter.startColor;
    emitter.points.insert(emitter.points.begin(), pt);

    if (static_cast<int>(emitter.points.size()) > emitter.maxPoints) {
        emitter.points.pop_back();
    }
}

void Trail::setPosition3D(const std::string& name, float x, float y, float z) { setPosition3D(name, {x, y, z}); }

void Trail::setPosition3D(const std::string& name, const sf::Vector3f& pos) {
    auto it = m_emitters.find(name);
    if (it == m_emitters.end() || !it->second.active) return;

    auto& emitter = it->second;
    emitter.use3D = true;

    if (!emitter.points3D.empty()) {
        sf::Vector3f diff = pos - emitter.points3D.front().position;
        if (diff.x*diff.x + diff.y*diff.y + diff.z*diff.z < emitter.minDistance * emitter.minDistance) return;
    }

    TrailPoint3D pt;
    pt.position = pos;
    pt.lifetime = emitter.lifetime;
    pt.size = emitter.size;
    pt.color = emitter.startColor;

    if (!emitter.points3D.empty()) {
        sf::Vector3f diff = pos - emitter.points3D.front().position;
        float len = std::sqrt(diff.x*diff.x + diff.y*diff.y + diff.z*diff.z);
        if (len > 0.001f) pt.tangent = {diff.x/len, diff.y/len, diff.z/len};
    }

    emitter.points3D.insert(emitter.points3D.begin(), pt);
    if (static_cast<int>(emitter.points3D.size()) > emitter.maxPoints) emitter.points3D.pop_back();
    for (size_t i = 0; i < emitter.points3D.size(); ++i) {
        emitter.points3D[i].texCoordU = static_cast<float>(i) / std::max(1.f, static_cast<float>(emitter.points3D.size() - 1));
    }
}

void Trail::setActive(const std::string& name, bool active) { if (m_emitters.count(name)) m_emitters[name].active = active; }
void Trail::setColors(const std::string& name, const sf::Color& start, const sf::Color& end) {
    if (m_emitters.count(name)) { m_emitters[name].startColor = start; m_emitters[name].endColor = end; }
}
void Trail::setLifetime(const std::string& name, float lifetime) { if (m_emitters.count(name)) m_emitters[name].lifetime = lifetime; }
void Trail::setSize(const std::string& name, float size, float endSize) {
    if (m_emitters.count(name)) { m_emitters[name].size = size; m_emitters[name].endSize = endSize; }
}
void Trail::setMaxPoints(const std::string& name, int max) { if (m_emitters.count(name)) m_emitters[name].maxPoints = max; }
void Trail::setMinDistance(const std::string& name, float distance) { if (m_emitters.count(name)) m_emitters[name].minDistance = distance; }
void Trail::setTexture(const std::string& name, sf::Texture& texture) { if (m_emitters.count(name)) m_emitters[name].texture = &texture; }
void Trail::setRenderType(const std::string& name, TrailRenderType type) {
    if (m_emitters.count(name)) {
        m_emitters[name].renderType = type;
        m_emitters[name].use3D = (type == TrailRenderType::Ribbon3D ||
                                  type == TrailRenderType::Mesh3D ||
                                  type == TrailRenderType::Energy3D);
    }
}
void Trail::setUse3D(const std::string& name, bool use3D) { if (m_emitters.count(name)) m_emitters[name].use3D = use3D; }
void Trail::setCustomRender(const std::string& name, std::function<void(sf::RenderWindow&, const std::vector<TrailPoint>&)> renderFunc) {
    if (m_emitters.count(name)) m_emitters[name].customRender = std::move(renderFunc);
}
void Trail::setCustomRender3D(const std::string& name, std::function<void(sf::RenderWindow&, const std::vector<TrailPoint3D>&, const sf::Vector3f&)> renderFunc) {
    if (m_emitters.count(name)) m_emitters[name].customRender3D = std::move(renderFunc);
}
void Trail::clearPoints(const std::string& name) {
    if (m_emitters.count(name)) { m_emitters[name].points.clear(); m_emitters[name].points3D.clear(); }
}

// =========================================================
// UPDATE
// =========================================================
void Trail::update(float dt) {
    m_time += dt;
    for (auto& pair : m_emitters) {
        auto& emitter = pair.second;
        for (auto it = emitter.points.begin(); it != emitter.points.end();) {
            it->age += dt;
            if (it->age >= it->lifetime) { it = emitter.points.erase(it); continue; }
            float t = it->age / std::max(0.0001f, it->lifetime);
            it->color = lerpColor(emitter.startColor, emitter.endColor, t);
            it->size  = emitter.size + (emitter.endSize - emitter.size) * t;
            ++it;
        }
        for (auto it = emitter.points3D.begin(); it != emitter.points3D.end();) {
            it->age += dt;
            if (it->age >= it->lifetime) { it = emitter.points3D.erase(it); continue; }
            float t = it->age / std::max(0.0001f, it->lifetime);
            it->color = lerpColor(emitter.startColor, emitter.endColor, t);
            it->size  = emitter.size + (emitter.endSize - emitter.size) * t;
            ++it;
        }
    }
}

// =========================================================
// HELPER : RUBAN TEXTURÉ DOUX (MULTI-COUCHES)
// =========================================================
void Trail::drawTexturedRibbonPass(sf::RenderWindow& window,
                                   const std::vector<sf::Vector2f>& positions,
                                   const std::vector<float>& widths,
                                   const std::vector<sf::Color>& colors,
                                   sf::BlendMode blend,
                                   const sf::Texture* tex) const {
    const size_t n = positions.size();
    if (n < 2) return;

    sf::VertexArray strip(sf::PrimitiveType::TriangleStrip, n * 2);
    float texH = tex ? static_cast<float>(tex->getSize().y) : 1.f;
    float texW = tex ? static_cast<float>(tex->getSize().x) : 1.f;

    sf::Vector2f prevPerp = {0.f, 1.f};
    for (size_t i = 0; i < n; ++i) {
        sf::Vector2f dir = {1.f, 0.f};
        if (i + 1 < n && i > 0) {
            dir = positions[i + 1] - positions[i - 1];
        } else if (i + 1 < n) {
            dir = positions[i + 1] - positions[i];
        } else {
            dir = positions[i] - positions[i - 1];
        }
        float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
        sf::Vector2f perp = (len > 0.0001f) ? sf::Vector2f{-dir.y / len, dir.x / len} : prevPerp;
        prevPerp = perp;

        float u = (static_cast<float>(i) / (n - 1)) * texW;
        strip[i * 2].position     = positions[i] + perp * widths[i];
        strip[i * 2].color        = colors[i];
        strip[i * 2].texCoords    = {u, 0.f};

        strip[i * 2 + 1].position  = positions[i] - perp * widths[i];
        strip[i * 2 + 1].color     = colors[i];
        strip[i * 2 + 1].texCoords = {u, texH};
    }

    sf::RenderStates states(blend);
    if (tex) states.texture = tex;
    window.draw(strip, states);
}

// =========================================================
// RENDER PRINCIPAL
// =========================================================
void Trail::render(sf::RenderWindow& window) {
    ensureSoftTextures();

    for (auto& pair : m_emitters) {
        auto& emitter = pair.second;
        if (!emitter.active) continue;

        if (emitter.use3D) {
            if (emitter.points3D.size() < 2) continue;
            switch (emitter.renderType) {
                case TrailRenderType::Ribbon3D: renderRibbon3D(window, emitter); break;
                case TrailRenderType::Mesh3D:   renderMesh3D(window, emitter); break;
                case TrailRenderType::Energy3D: renderEnergy3D(window, emitter); break;
                case TrailRenderType::Custom:
                    if (emitter.customRender3D) emitter.customRender3D(window, emitter.points3D, m_cameraPosition);
                    break;
                default: renderRibbon3D(window, emitter); break;
            }
        } else {
            if (emitter.points.size() < 2) continue;
            switch (emitter.renderType) {
                case TrailRenderType::Line:      renderLine(window, emitter); break;
                case TrailRenderType::Circles:   renderCircles(window, emitter); break;
                case TrailRenderType::Ribbon:    renderRibbon(window, emitter); break;
                case TrailRenderType::Ghost:     renderGhost(window, emitter); break;
                case TrailRenderType::Flame:     renderFlame(window, emitter); break;
                case TrailRenderType::Lightning: renderLightning(window, emitter); break;
                case TrailRenderType::Sparkles:  renderSparkles(window, emitter); break;
                case TrailRenderType::Laser:     renderLaser(window, emitter); break;
                case TrailRenderType::Dotted:    renderDotted(window, emitter); break;
                case TrailRenderType::Rainbow:   renderRainbow(window, emitter); break;
                case TrailRenderType::Ice:       renderIce(window, emitter); break;
                case TrailRenderType::Smoke:     renderSmoke(window, emitter); break;
                case TrailRenderType::Pixel:     renderPixel(window, emitter); break;
                case TrailRenderType::Custom:
                    if (emitter.customRender) emitter.customRender(window, emitter.points);
                    break;
                default: renderRibbon(window, emitter); break;
            }
        }
    }
}

void Trail::renderLine(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    std::vector<sf::Vector2f> pos(n);
    std::vector<float> wCore(n), wHalo(n);
    std::vector<sf::Color> cCore(n), cHalo(n);
    for (size_t i = 0; i < n; ++i) {
        pos[i] = emitter.points[i].position;
        float t = 1.f - static_cast<float>(i) / (n - 1);
        wCore[i] = std::max(1.5f, emitter.points[i].size * 0.45f * t);
        wHalo[i] = wCore[i] * 3.8f;
        cCore[i] = emitter.points[i].color;
        cHalo[i] = sf::Color(cCore[i].r, cCore[i].g, cCore[i].b,
                             static_cast<uint8_t>(cCore[i].a * 0.32f * m_glowIntensity));
    }
    if (m_enableGlow) {
        drawTexturedRibbonPass(window, pos, wHalo, cHalo, sf::BlendAdd, &m_softBeamTex);
    }
    drawTexturedRibbonPass(window, pos, wCore, cCore, sf::BlendAlpha, &m_softBeamTex);
}

void Trail::renderCircles(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    sf::VertexArray batch(sf::PrimitiveType::Triangles, n * 6);
    float tw = static_cast<float>(m_softOrbTex.getSize().x);
    float th = static_cast<float>(m_softOrbTex.getSize().y);

    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        float r = pt.size * (m_enableGlow ? 1.8f : 1.0f);
        sf::Color col = pt.color;
        size_t b = i * 6;
        batch[b+0] = sf::Vertex{{pt.position.x - r, pt.position.y - r}, col, {0.f, 0.f}};
        batch[b+1] = sf::Vertex{{pt.position.x + r, pt.position.y - r}, col, {tw,  0.f}};
        batch[b+2] = sf::Vertex{{pt.position.x + r, pt.position.y + r}, col, {tw,  th}};
        batch[b+3] = sf::Vertex{{pt.position.x - r, pt.position.y - r}, col, {0.f, 0.f}};
        batch[b+4] = sf::Vertex{{pt.position.x + r, pt.position.y + r}, col, {tw,  th}};
        batch[b+5] = sf::Vertex{{pt.position.x - r, pt.position.y + r}, col, {0.f, th}};
    }
    sf::RenderStates st(m_enableGlow ? sf::BlendAdd : sf::BlendAlpha);
    st.texture = &m_softOrbTex;
    window.draw(batch, st);
}

void Trail::renderRibbon(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    std::vector<sf::Vector2f> pos(n);
    std::vector<float> wCore(n), wMid(n), wOuter(n);
    std::vector<sf::Color> cCore(n), cMid(n), cOuter(n);

    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        pos[i] = pt.position;
        float headFade = std::sin(std::min(1.f, static_cast<float>(i) / 3.f) * 1.570796f);
        float w = pt.size * 0.5f * (0.35f + 0.65f * headFade);

        wCore[i]  = w * 0.65f;
        wMid[i]   = w * 1.65f;
        wOuter[i] = w * 3.1f;

        cCore[i]  = sf::Color(
            static_cast<uint8_t>(std::min(255, pt.color.r + 70)),
            static_cast<uint8_t>(std::min(255, pt.color.g + 70)),
            static_cast<uint8_t>(std::min(255, pt.color.b + 70)),
            pt.color.a);
        cMid[i]   = sf::Color(pt.color.r, pt.color.g, pt.color.b,
                              static_cast<uint8_t>(pt.color.a * 0.45f * m_glowIntensity));
        cOuter[i] = sf::Color(pt.color.r, pt.color.g, pt.color.b,
                              static_cast<uint8_t>(pt.color.a * 0.18f * m_glowIntensity));
    }

    const sf::Texture* tex = emitter.texture ? emitter.texture : &m_softBeamTex;
    if (m_enableGlow) {
        drawTexturedRibbonPass(window, pos, wOuter, cOuter, sf::BlendAdd, &m_softBeamTex);
        drawTexturedRibbonPass(window, pos, wMid,   cMid,   sf::BlendAdd, &m_softBeamTex);
    }
    drawTexturedRibbonPass(window, pos, wCore, cCore, m_enableGlow ? sf::BlendAdd : sf::BlendAlpha, tex);
}

void Trail::renderGhost(sf::RenderWindow& window, const TrailEmitter& emitter) {
    if (!emitter.texture) { renderCircles(window, emitter); return; }
    for (size_t i = 0; i < emitter.points.size(); i += 2) {
        const auto& pt = emitter.points[i];
        sf::Sprite s(*emitter.texture);
        auto sz = emitter.texture->getSize();
        s.setOrigin({sz.x * 0.5f, sz.y * 0.5f});
        s.setPosition(pt.position);
        float sc = pt.size / std::max(1.f, static_cast<float>(sz.x));
        s.setScale({sc, sc});
        s.setColor(pt.color);
        window.draw(s, m_enableGlow ? sf::BlendAdd : sf::BlendAlpha);
    }
}

void Trail::renderFlame(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    std::vector<sf::Vector2f> pos(n);
    std::vector<float> wCore(n), wFlame(n);
    std::vector<sf::Color> cCore(n), cFlame(n);

    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        float ratio = static_cast<float>(i) / std::max<size_t>(1, n - 1);
        float flick = std::sin(m_time * 16.f + i * 0.8f) * (6.f * ratio);
        pos[i] = {pt.position.x + flick, pt.position.y - ratio * 18.f};
        wFlame[i] = pt.size * (1.2f + 0.5f * std::sin(m_time * 12.f + i));
        wCore[i]  = pt.size * 0.45f * (1.f - ratio * 0.7f);
        cFlame[i] = pt.color;
        cCore[i]  = sf::Color(255, 250, 200, static_cast<uint8_t>(pt.color.a * 0.9f));
    }
    drawTexturedRibbonPass(window, pos, wFlame, cFlame, sf::BlendAdd, &m_softBeamTex);
    drawTexturedRibbonPass(window, pos, wCore,  cCore,  sf::BlendAdd, &m_softBeamTex);
}

void Trail::renderLightning(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    std::vector<sf::Vector2f> pos(n);
    std::vector<float> wCore(n), wHalo(n);
    std::vector<sf::Color> cCore(n), cHalo(n);

    int seed = static_cast<int>(m_time * 24.f);
    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        float jitter = (i == 0 || i + 1 == n) ? 0.f
            : std::sin(static_cast<float>(i * 19 + seed) * 1.7f) * (pt.size * 0.9f);
        float jitterY = (i == 0 || i + 1 == n) ? 0.f
            : std::cos(static_cast<float>(i * 23 + seed) * 2.1f) * (pt.size * 0.9f);
        pos[i] = {pt.position.x + jitter, pt.position.y + jitterY};
        wCore[i] = std::max(1.5f, pt.size * 0.22f);
        wHalo[i] = pt.size * 1.4f;
        cCore[i] = sf::Color(240, 250, 255, pt.color.a);
        cHalo[i] = sf::Color(pt.color.r, pt.color.g, pt.color.b, static_cast<uint8_t>(pt.color.a * 0.55f));
    }
    drawTexturedRibbonPass(window, pos, wHalo, cHalo, sf::BlendAdd, &m_softBeamTex);
    drawTexturedRibbonPass(window, pos, wCore, cCore, sf::BlendAdd, &m_softBeamTex);
}

void Trail::renderSparkles(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    float tw = static_cast<float>(m_softOrbTex.getSize().x);
    float th = static_cast<float>(m_softOrbTex.getSize().y);

    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        float twinkle = 0.5f + 0.5f * std::sin(m_time * 10.f + i * 1.9f);
        float r = pt.size * (0.8f + twinkle * 0.8f);
        sf::Vector2f off{std::sin(i * 2.7f + pt.age * 4.f) * 10.f,
                         std::cos(i * 3.1f + pt.age * 4.f) * 10.f};
        sf::Vector2f p = pt.position + off;

        // Halo doux
        sf::Color hc = pt.color;
        hc.a = static_cast<uint8_t>(hc.a * 0.65f);
        batch.append(sf::Vertex{{p.x - r, p.y - r}, hc, {0.f, 0.f}});
        batch.append(sf::Vertex{{p.x + r, p.y - r}, hc, {tw,  0.f}});
        batch.append(sf::Vertex{{p.x + r, p.y + r}, hc, {tw,  th}});
        batch.append(sf::Vertex{{p.x - r, p.y - r}, hc, {0.f, 0.f}});
        batch.append(sf::Vertex{{p.x + r, p.y + r}, hc, {tw,  th}});
        batch.append(sf::Vertex{{p.x - r, p.y + r}, hc, {0.f, th}});
    }
    sf::RenderStates st(sf::BlendAdd);
    st.texture = &m_softOrbTex;
    window.draw(batch, st);
}

void Trail::renderLaser(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    std::vector<sf::Vector2f> pos(n);
    std::vector<float> wCore(n), wHalo(n);
    std::vector<sf::Color> cCore(n), cHalo(n);
    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        pos[i] = pt.position;
        wCore[i] = pt.size * 0.25f;
        wHalo[i] = pt.size * 1.8f;
        cCore[i] = sf::Color(255, 255, 255, pt.color.a);
        cHalo[i] = sf::Color(pt.color.r, pt.color.g, pt.color.b, static_cast<uint8_t>(pt.color.a * 0.6f));
    }
    drawTexturedRibbonPass(window, pos, wHalo, cHalo, sf::BlendAdd, &m_softBeamTex);
    drawTexturedRibbonPass(window, pos, wCore, cCore, sf::BlendAdd, &m_softBeamTex);
}

void Trail::renderDotted(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    float tw = static_cast<float>(m_softOrbTex.getSize().x);
    float th = static_cast<float>(m_softOrbTex.getSize().y);
    for (size_t i = 0; i < n; i += 2) {
        const auto& pt = emitter.points[i];
        float r = pt.size * 1.15f;
        batch.append(sf::Vertex{{pt.position.x - r, pt.position.y - r}, pt.color, {0.f, 0.f}});
        batch.append(sf::Vertex{{pt.position.x + r, pt.position.y - r}, pt.color, {tw,  0.f}});
        batch.append(sf::Vertex{{pt.position.x + r, pt.position.y + r}, pt.color, {tw,  th}});
        batch.append(sf::Vertex{{pt.position.x - r, pt.position.y - r}, pt.color, {0.f, 0.f}});
        batch.append(sf::Vertex{{pt.position.x + r, pt.position.y + r}, pt.color, {tw,  th}});
        batch.append(sf::Vertex{{pt.position.x - r, pt.position.y + r}, pt.color, {0.f, th}});
    }
    sf::RenderStates st(sf::BlendAdd);
    st.texture = &m_softOrbTex;
    window.draw(batch, st);
}

void Trail::renderRainbow(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    std::vector<sf::Vector2f> pos(n);
    std::vector<float> wCore(n), wHalo(n);
    std::vector<sf::Color> cCore(n), cHalo(n);
    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        pos[i] = pt.position;
        float w = std::max(2.f, pt.size * 0.55f);
        wCore[i] = w * 0.7f;
        wHalo[i] = w * 2.4f;
        float hue = std::fmod(m_time * 180.f + static_cast<float>(i) * 14.f, 360.f);
        float c = 1.f, x = 1.f - std::fabs(std::fmod(hue / 60.f, 2.f) - 1.f);
        float r=0, g=0, b=0;
        if (hue < 60) { r=c; g=x; } else if (hue < 120) { r=x; g=c; }
        else if (hue < 180) { g=c; b=x; } else if (hue < 240) { g=x; b=c; }
        else if (hue < 300) { r=x; b=c; } else { r=c; b=x; }
        cCore[i] = sf::Color(static_cast<uint8_t>(r*255), static_cast<uint8_t>(g*255), static_cast<uint8_t>(b*255), pt.color.a);
        cHalo[i] = sf::Color(cCore[i].r, cCore[i].g, cCore[i].b, static_cast<uint8_t>(pt.color.a * 0.4f * m_glowIntensity));
    }
    if (m_enableGlow) drawTexturedRibbonPass(window, pos, wHalo, cHalo, sf::BlendAdd, &m_softBeamTex);
    drawTexturedRibbonPass(window, pos, wCore, cCore, sf::BlendAdd, &m_softBeamTex);
}

void Trail::renderIce(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        float r = pt.size * 0.9f;
        float ang = i * 0.6f + m_time * 2.f;
        float ca = std::cos(ang), sa = std::sin(ang);
        sf::Vector2f p0{pt.position.x - sa * r, pt.position.y + ca * r};
        sf::Vector2f p1{pt.position.x + ca * r * 0.65f, pt.position.y + sa * r * 0.65f};
        sf::Vector2f p2{pt.position.x + sa * r, pt.position.y - ca * r};
        sf::Vector2f p3{pt.position.x - ca * r * 0.65f, pt.position.y - sa * r * 0.65f};
        sf::Color col(180, 240, 255, pt.color.a);
        batch.append(sf::Vertex{p0, col}); batch.append(sf::Vertex{p1, sf::Color(255,255,255,pt.color.a)}); batch.append(sf::Vertex{p2, col});
        batch.append(sf::Vertex{p0, col}); batch.append(sf::Vertex{p2, col}); batch.append(sf::Vertex{p3, col});
    }
    window.draw(batch, sf::BlendAdd);
}

void Trail::renderSmoke(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    sf::VertexArray batch(sf::PrimitiveType::Triangles, n * 6);
    float tw = static_cast<float>(m_softOrbTex.getSize().x);
    float th = static_cast<float>(m_softOrbTex.getSize().y);
    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        float ageRatio = pt.age / std::max(0.01f, pt.lifetime);
        float r = (pt.size * 1.1f) * (1.f + ageRatio * 2.2f);
        sf::Color col = pt.color;
        col.a = static_cast<uint8_t>(col.a * 0.45f);
        size_t b = i * 6;
        batch[b+0] = sf::Vertex{{pt.position.x - r, pt.position.y - r}, col, {0.f, 0.f}};
        batch[b+1] = sf::Vertex{{pt.position.x + r, pt.position.y - r}, col, {tw,  0.f}};
        batch[b+2] = sf::Vertex{{pt.position.x + r, pt.position.y + r}, col, {tw,  th}};
        batch[b+3] = sf::Vertex{{pt.position.x - r, pt.position.y - r}, col, {0.f, 0.f}};
        batch[b+4] = sf::Vertex{{pt.position.x + r, pt.position.y + r}, col, {tw,  th}};
        batch[b+5] = sf::Vertex{{pt.position.x - r, pt.position.y + r}, col, {0.f, th}};
    }
    sf::RenderStates st(sf::BlendAlpha);
    st.texture = &m_softOrbTex;
    window.draw(batch, st);
}

void Trail::renderPixel(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const size_t n = emitter.points.size();
    sf::VertexArray batch(sf::PrimitiveType::Triangles, n * 6);
    for (size_t i = 0; i < n; ++i) {
        const auto& pt = emitter.points[i];
        float hs = std::max(2.f, std::floor(pt.size * 0.65f));
        float px = std::floor(pt.position.x / 4.f) * 4.f;
        float py = std::floor(pt.position.y / 4.f) * 4.f;
        size_t b = i * 6;
        batch[b+0] = sf::Vertex{{px - hs, py - hs}, pt.color};
        batch[b+1] = sf::Vertex{{px + hs, py - hs}, pt.color};
        batch[b+2] = sf::Vertex{{px + hs, py + hs}, pt.color};
        batch[b+3] = sf::Vertex{{px - hs, py - hs}, pt.color};
        batch[b+4] = sf::Vertex{{px + hs, py + hs}, pt.color};
        batch[b+5] = sf::Vertex{{px - hs, py + hs}, pt.color};
    }
    window.draw(batch);
}

// =========================================================
// RENDUS 3D PROJETÉS EN PERSPECTIVE AVEC GLOW DOUX
// =========================================================
void Trail::renderRibbon3D(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const sf::View& view = window.getView();
    std::vector<sf::Vector2f> pos;
    std::vector<float> wCore, wHalo;
    std::vector<sf::Color> cCore, cHalo;
    pos.reserve(emitter.points3D.size());

    for (const auto& pt : emitter.points3D) {
        sf::Vector2f scr;
        float sc = 1.f;
        if (project3D(pt.position, view, scr, sc)) {
            pos.push_back(scr);
            float w = std::max(1.5f, pt.size * sc * 0.55f);
            wCore.push_back(w * 0.6f);
            wHalo.push_back(w * 2.4f);
            cCore.push_back(pt.color);
            cHalo.push_back(sf::Color(pt.color.r, pt.color.g, pt.color.b,
                                      static_cast<uint8_t>(pt.color.a * 0.45f * m_glowIntensity)));
        }
    }
    if (pos.size() < 2) return;
    if (m_enableGlow) drawTexturedRibbonPass(window, pos, wHalo, cHalo, sf::BlendAdd, &m_softBeamTex);
    drawTexturedRibbonPass(window, pos, wCore, cCore, m_enableGlow ? sf::BlendAdd : sf::BlendAlpha, &m_softBeamTex);
}

void Trail::renderMesh3D(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const sf::View& view = window.getView();
    std::vector<sf::Vector2f> pos;
    std::vector<float> wCore, wHalo;
    std::vector<sf::Color> cCore, cHalo;
    sf::Vector3f lightDir = {0.3f, 0.8f, -0.5f};

    for (const auto& pt : emitter.points3D) {
        sf::Vector2f scr;
        float sc = 1.f;
        if (project3D(pt.position, view, scr, sc)) {
            float lum = std::max(0.45f,
                std::min(1.0f, 0.65f + 0.35f * (pt.tangent.x * lightDir.x + pt.tangent.y * lightDir.y + pt.tangent.z * lightDir.z)));
            sf::Color shaded(
                static_cast<uint8_t>(pt.color.r * lum),
                static_cast<uint8_t>(pt.color.g * lum),
                static_cast<uint8_t>(pt.color.b * lum),
                pt.color.a);
            pos.push_back(scr);
            float w = std::max(1.5f, pt.size * sc * 0.65f);
            wCore.push_back(w * 0.7f);
            wHalo.push_back(w * 2.5f);
            cCore.push_back(shaded);
            cHalo.push_back(sf::Color(shaded.r, shaded.g, shaded.b,
                                      static_cast<uint8_t>(shaded.a * 0.45f * m_glowIntensity)));
        }
    }
    if (pos.size() < 2) return;
    if (m_enableGlow) drawTexturedRibbonPass(window, pos, wHalo, cHalo, sf::BlendAdd, &m_softBeamTex);
    drawTexturedRibbonPass(window, pos, wCore, cCore, m_enableGlow ? sf::BlendAdd : sf::BlendAlpha, &m_softBeamTex);
}

void Trail::renderEnergy3D(sf::RenderWindow& window, const TrailEmitter& emitter) {
    const sf::View& view = window.getView();
    std::vector<sf::Vector2f> pos1, pos2;
    std::vector<float> w1, w2;
    std::vector<sf::Color> c1, c2;

    for (size_t i = 0; i < emitter.points3D.size(); ++i) {
        const auto& pt = emitter.points3D[i];
        float phase = m_time * 8.f + static_cast<float>(i) * 0.45f;
        float rad = pt.size * 1.1f;
        sf::Vector3f pA = {pt.position.x + std::cos(phase) * rad, pt.position.y + std::sin(phase) * rad, pt.position.z};
        sf::Vector3f pB = {pt.position.x - std::cos(phase) * rad, pt.position.y - std::sin(phase) * rad, pt.position.z};
        sf::Vector2f sA, sB;
        float scA = 1.f, scB = 1.f;
        if (project3D(pA, view, sA, scA) && project3D(pB, view, sB, scB)) {
            pos1.push_back(sA);
            pos2.push_back(sB);
            w1.push_back(std::max(1.5f, pt.size * scA * 0.5f));
            w2.push_back(std::max(1.5f, pt.size * scB * 0.5f));
            c1.push_back(pt.color);
            c2.push_back(sf::Color(255, 255, 255, pt.color.a));
        }
    }
    drawTexturedRibbonPass(window, pos1, w1, c1, sf::BlendAdd, &m_softBeamTex);
    drawTexturedRibbonPass(window, pos2, w2, c2, sf::BlendAdd, &m_softBeamTex);
}

// =========================================================
// UTILITAIRES
// =========================================================
sf::Color Trail::lerpColor(const sf::Color& a, const sf::Color& b, float t) const {
    return sf::Color(
        static_cast<uint8_t>(a.r + (static_cast<int>(b.r) - static_cast<int>(a.r)) * t),
        static_cast<uint8_t>(a.g + (static_cast<int>(b.g) - static_cast<int>(a.g)) * t),
        static_cast<uint8_t>(a.b + (static_cast<int>(b.b) - static_cast<int>(a.b)) * t),
        static_cast<uint8_t>(a.a + (static_cast<int>(b.a) - static_cast<int>(a.a)) * t)
    );
}

sf::Vector3f Trail::lerpVector3(const sf::Vector3f& a, const sf::Vector3f& b, float t) const {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

size_t Trail::getCount() const { return m_emitters.size(); }
size_t Trail::getPointCount(const std::string& name) const {
    auto it = m_emitters.find(name);
    if (it == m_emitters.end()) return 0;
    return it->second.use3D ? it->second.points3D.size() : it->second.points.size();
}

} // namespace Effects
} // namespace win