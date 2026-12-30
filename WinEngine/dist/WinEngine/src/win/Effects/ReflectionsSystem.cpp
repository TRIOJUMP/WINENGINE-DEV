// win/Effects/ReflectionsSystem.cpp
#include <win/Effects/ReflectionsSystem.hpp>
#include <win/Utils/Logger.hpp>
#include <algorithm>
#include <cmath>

namespace win {
namespace Effects {

// =========================================================
// SHADERS SOURCES (GLSL 120 compatible SFML 3)
// =========================================================

static const char* s_blurFrag = R"(#version 120
uniform sampler2D u_texture;
uniform float u_amount;
uniform vec2 u_texelSize;
uniform vec2 u_dir;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 blur = vec4(0.0);
    float total = 0.0;
    float spread = clamp(u_amount * 3.0, 0.5, 4.0);
    vec2 stepUv = u_dir * u_texelSize * spread;

    for (float i = -3.0; i <= 3.0; i += 1.0) {
        float w = exp(-(i * i) / 4.5);
        blur += texture2D(u_texture, clamp(uv + stepUv * i, 0.0, 1.0)) * w;
        total += w;
    }
    gl_FragColor = (blur / max(total, 0.0001)) * gl_Color;
}
)";

static const char* s_waveFrag = R"(#version 120
uniform sampler2D u_texture;
uniform float u_amplitude;
uniform float u_speed;
uniform float u_time;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float t = u_time * max(u_speed, 0.1);
    float wave1 = sin(uv.y * 55.0 + t * 1.6) * 0.65;
    float wave2 = sin(uv.y * 120.0 - t * 2.3 + uv.x * 12.0) * 0.35;
    float offsetX = (wave1 + wave2) * u_amplitude * 0.0075;
    float offsetY = cos(uv.x * 35.0 + t * 1.1) * u_amplitude * 0.0025;

    vec4 col = texture2D(u_texture, clamp(uv + vec2(offsetX, offsetY), 0.0, 1.0));
    float shimmer = 1.0 + 0.08 * sin(uv.y * 80.0 + t * 2.0) * clamp(u_amplitude, 0.0, 1.0);
    gl_FragColor = vec4(col.rgb * shimmer, col.a) * gl_Color;
}
)";

static const char* s_glowFrag = R"(#version 120
uniform sampler2D u_texture;
uniform float u_intensity;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 color = texture2D(u_texture, uv);
    float alpha = clamp(color.a * (0.65 + u_intensity * 0.55), 0.0, 1.0);
    gl_FragColor = vec4(color.rgb * (1.0 + u_intensity * 0.65), alpha) * gl_Color;
}
)";

static const char* s_shadowFrag = R"(#version 120
uniform sampler2D u_texture;
uniform float u_softness;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 color = texture2D(u_texture, uv);
    float alpha = color.a * (0.3 + u_softness * 0.7);
    gl_FragColor = vec4(0.0, 0.0, 0.0, alpha) * gl_Color;
}
)";

static const char* s_fadeVert = R"(#version 120
varying float v_worldY;

void main() {
    v_worldY = gl_Vertex.y;
    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
    gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;
    gl_FrontColor = gl_Color;
}
)";

static const char* s_fadeFrag = R"(#version 120
uniform sampler2D u_texture;
uniform float u_groundY;
uniform float u_reflHeight;
uniform float u_fadeStrength;
uniform float u_fadePower;
uniform float u_clipAbove;
varying float v_worldY;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    vec4 col = texture2D(u_texture, uv) * gl_Color;

    if (u_clipAbove > 0.5 && v_worldY < u_groundY) {
        discard;
    }

    float t = clamp((v_worldY - u_groundY) / max(u_reflHeight, 1.0), 0.0, 1.0);
    float fade = 1.0 - clamp(u_fadeStrength, 0.0, 1.0) * pow(t, max(u_fadePower, 0.1));
    col.a *= clamp(fade, 0.0, 1.0);

    gl_FragColor = col;
}
)";

// =========================================================
// GROUNDSHADOW (MAILLAGE RADIAL DOUX)
// =========================================================

GroundShadow::GroundShadow() {
    rebuildMesh();
}

void GroundShadow::rebuildMesh() {
    const int segments = 36;
    const float r = std::max(1.0f, m_config.radius);
    const float soft = std::max(0.0f, std::min(1.0f, m_config.softness));
    const float innerR = r * (1.0f - soft);
    const uint8_t centerAlpha = static_cast<uint8_t>(std::max(0.0f, std::min(1.0f, m_config.opacity)) * 255.0f);

    sf::Color innerColor(m_config.color.r, m_config.color.g, m_config.color.b, centerAlpha);
    sf::Color outerColor(m_config.color.r, m_config.color.g, m_config.color.b, (soft > 0.01f) ? 0 : centerAlpha);

    // TriangleFan pour le coeur + bord dégradé (ou 2 anneaux via Triangles pour un bord doux précis)
    m_mesh.setPrimitiveType(sf::PrimitiveType::Triangles);
    m_mesh.clear();

    const float twoPi = 6.28318530718f;
    for (int i = 0; i < segments; ++i) {
        float a0 = (static_cast<float>(i) / segments) * twoPi;
        float a1 = (static_cast<float>(i + 1) / segments) * twoPi;
        float c0 = std::cos(a0), s0 = std::sin(a0);
        float c1 = std::cos(a1), s1 = std::sin(a1);

        if (innerR > 0.5f) {
            sf::Vector2f pIn0(c0 * innerR, s0 * innerR);
            sf::Vector2f pIn1(c1 * innerR, s1 * innerR);
            // Coeur plein
            m_mesh.append(sf::Vertex{{0.f, 0.f}, innerColor});
            m_mesh.append(sf::Vertex{pIn0, innerColor});
            m_mesh.append(sf::Vertex{pIn1, innerColor});

            if (soft > 0.01f) {
                sf::Vector2f pOut0(c0 * r, s0 * r);
                sf::Vector2f pOut1(c1 * r, s1 * r);
                m_mesh.append(sf::Vertex{pIn0, innerColor});
                m_mesh.append(sf::Vertex{pOut0, outerColor});
                m_mesh.append(sf::Vertex{pOut1, outerColor});

                m_mesh.append(sf::Vertex{pIn0, innerColor});
                m_mesh.append(sf::Vertex{pOut1, outerColor});
                m_mesh.append(sf::Vertex{pIn1, innerColor});
            }
        } else {
            sf::Vector2f pOut0(c0 * r, s0 * r);
            sf::Vector2f pOut1(c1 * r, s1 * r);
            m_mesh.append(sf::Vertex{{0.f, 0.f}, innerColor});
            m_mesh.append(sf::Vertex{pOut0, outerColor});
            m_mesh.append(sf::Vertex{pOut1, outerColor});
        }
    }
}

void GroundShadow::setConfig(const ShadowConfig& config) {
    m_config = config;
    setScale({config.scaleX, config.scaleY});
    rebuildMesh();
}

void GroundShadow::setRadius(float radius) {
    m_config.radius = radius;
    rebuildMesh();
}

void GroundShadow::setOpacity(float opacity) {
    m_config.opacity = opacity;
    rebuildMesh();
}

void GroundShadow::setColor(const sf::Color& color) {
    m_config.color = color;
    rebuildMesh();
}

void GroundShadow::setShadowScale(float x, float y) {
    m_config.scaleX = x;
    m_config.scaleY = y;
    setScale({x, y});
}

void GroundShadow::setOffset(const sf::Vector2f& offset) {
    m_config.offset = offset;
}

void GroundShadow::setSoftness(float softness) {
    m_config.softness = softness;
    rebuildMesh();
}

void GroundShadow::setSkew(float skewX) {
    m_config.skewX = skewX;
}

void GroundShadow::draw(sf::RenderTarget& target, sf::RenderStates states) const {
    if (std::abs(m_config.skewX) > 0.0001f) {
        sf::Transform skewTransform(
            1.f, -m_config.skewX, 0.f,
            0.f, 1.f, 0.f,
            0.f, 0.f, 1.f
        );
        states.transform *= getTransform() * skewTransform;
    } else {
        states.transform *= getTransform();
    }
    target.draw(m_mesh, states);
}

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR
// =========================================================

ReflectionsSystem::ReflectionsSystem() {
    WIN_LOG_INFO("ReflectionsSystem created");
}

ReflectionsSystem::~ReflectionsSystem() {
    WIN_LOG_INFO("ReflectionsSystem destroyed");
}

// =========================================================
// INITIALISATION & CAMÉRA
// =========================================================

bool ReflectionsSystem::init(unsigned int screenWidth, unsigned int screenHeight) {
    m_logicalSize = {std::max(1u, screenWidth), std::max(1u, screenHeight)};
    unsigned int rw = std::max(1u, static_cast<unsigned int>(std::lround(m_logicalSize.x * m_resolutionScale)));
    unsigned int rh = std::max(1u, static_cast<unsigned int>(std::lround(m_logicalSize.y * m_resolutionScale)));
    m_screenSize = {rw, rh};

    m_globalReflectionTexture = std::make_unique<sf::RenderTexture>();
    if (!m_globalReflectionTexture->resize(m_screenSize)) {
        WIN_LOG_ERROR("Failed to create global reflection texture");
        return false;
    }
    m_globalReflectionTexture->setSmooth(true);

    m_scratchTexture = std::make_unique<sf::RenderTexture>();
    if (!m_scratchTexture->resize(m_screenSize)) {
        WIN_LOG_ERROR("Failed to create scratch reflection texture");
        return false;
    }
    m_scratchTexture->setSmooth(true);

    initShaders();

    WIN_LOG_INFO("ReflectionsSystem initialized: " + std::to_string(screenWidth) + "x" + std::to_string(screenHeight));
    return true;
}

void ReflectionsSystem::initShaders() {
    bool ok = true;
    ok &= m_blurShader.loadFromMemory(s_blurFrag, sf::Shader::Type::Fragment);
    ok &= m_waveShader.loadFromMemory(s_waveFrag, sf::Shader::Type::Fragment);
    ok &= m_glowShader.loadFromMemory(s_glowFrag, sf::Shader::Type::Fragment);
    ok &= m_shadowShader.loadFromMemory(s_shadowFrag, sf::Shader::Type::Fragment);
    m_fadeShaderReady = m_fadeShader.loadFromMemory(s_fadeVert, s_fadeFrag);

    m_shadersReady = ok;
    if (!ok || !m_fadeShaderReady) {
        WIN_LOG_WARNING("Some shaders failed to load, reflections will use fallback rendering");
    }
}

void ReflectionsSystem::setScreenSize(unsigned int width, unsigned int height) {
    if (width == 0 || height == 0) return;
    m_logicalSize = {width, height};
    unsigned int rw = std::max(1u, static_cast<unsigned int>(std::lround(m_logicalSize.x * m_resolutionScale)));
    unsigned int rh = std::max(1u, static_cast<unsigned int>(std::lround(m_logicalSize.y * m_resolutionScale)));
    m_screenSize = {rw, rh};
    if (m_globalReflectionTexture) {
        (void)m_globalReflectionTexture->resize(m_screenSize);
    }
    if (m_scratchTexture) {
        (void)m_scratchTexture->resize(m_screenSize);
    }

    for (auto& pair : m_reflections) {
        if (pair.second.reflectionTexture) {
            (void)pair.second.reflectionTexture->resize(m_screenSize);
            updateReflectionTexture(pair.second);
        }
    }
}

void ReflectionsSystem::setResolutionScale(float scale) {
    float clamped = std::max(0.25f, std::min(2.0f, scale));
    if (std::abs(clamped - m_resolutionScale) < 0.001f) return;
    m_resolutionScale = clamped;
    setScreenSize(m_logicalSize.x, m_logicalSize.y);
}

void ReflectionsSystem::setView(const sf::View& view) {
    m_view = view;
    m_hasCustomView = true;
}

void ReflectionsSystem::resetView() {
    m_hasCustomView = false;
}

// =========================================================
// GESTION DES RÉFLEXIONS
// =========================================================

bool ReflectionsSystem::addReflection(const std::string& name, sf::Sprite& sprite, const ReflectionConfig& config) {
    if (!addReflection(name, static_cast<const sf::Drawable&>(sprite),
                       [&sprite]() { return sprite.getGlobalBounds(); }, config)) {
        return false;
    }
    m_reflections[name].targetSprite = &sprite;
    return true;
}

bool ReflectionsSystem::addReflection(const std::string& name, sf::Shape& shape, const ReflectionConfig& config) {
    return addReflection(name, static_cast<const sf::Drawable&>(shape),
                         [&shape]() { return shape.getGlobalBounds(); }, config);
}

bool ReflectionsSystem::addReflection(const std::string& name, sf::Text& text, const ReflectionConfig& config) {
    return addReflection(name, static_cast<const sf::Drawable&>(text),
                         [&text]() { return text.getGlobalBounds(); }, config);
}

bool ReflectionsSystem::addReflection(const std::string& name, const sf::Drawable& drawable,
                                      const sf::FloatRect& bounds, const ReflectionConfig& config) {
    return addReflection(name, drawable, [bounds]() { return bounds; }, config);
}

bool ReflectionsSystem::addReflection(const std::string& name, const sf::Drawable& drawable,
                                      std::function<sf::FloatRect()> boundsGetter, const ReflectionConfig& config) {
    if (m_reflections.find(name) != m_reflections.end()) {
        WIN_LOG_WARNING("Reflection already exists: " + name);
        return false;
    }

    if (m_screenSize.x == 0 || m_screenSize.y == 0) {
        init(1920, 1080);
    }

    ReflectionData data;
    data.name = name;
    data.targetDrawable = &drawable;
    data.boundsGetter = std::move(boundsGetter);
    data.config = config;
    data.active = true;
    data.isGroundShadow = false;

    data.reflectionTexture = std::make_unique<sf::RenderTexture>();
    if (!data.reflectionTexture->resize(m_screenSize)) {
        WIN_LOG_ERROR("Failed to create reflection texture for: " + name);
        return false;
    }
    data.reflectionTexture->setSmooth(true);

    data.reflectionSprite = std::make_unique<sf::Sprite>(data.reflectionTexture->getTexture());

    m_reflections[name] = std::move(data);
    updateReflectionTexture(m_reflections[name]);
    WIN_LOG_INFO("Reflection added: " + name);
    return true;
}

void ReflectionsSystem::removeReflection(const std::string& name) {
    m_reflections.erase(name);
    WIN_LOG_INFO("Reflection removed: " + name);
}

void ReflectionsSystem::updateReflection(const std::string& name, const ReflectionConfig& config) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config = config;
        WIN_LOG_DEBUG("Reflection updated: " + name);
    }
}

bool ReflectionsSystem::hasReflection(const std::string& name) const {
    return m_reflections.find(name) != m_reflections.end();
}

ReflectionData* ReflectionsSystem::getReflection(const std::string& name) {
    auto it = m_reflections.find(name);
    return it != m_reflections.end() ? &it->second : nullptr;
}

void ReflectionsSystem::clear() {
    m_reflections.clear();
    WIN_LOG_INFO("All reflections cleared");
}

void ReflectionsSystem::setActive(const std::string& name, bool active) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.active = active;
    }
}

// =========================================================
// OMBRES PORTÉES
// =========================================================

bool ReflectionsSystem::addGroundShadow(const std::string& name, sf::Sprite& sprite, const ShadowConfig& config) {
    if (!addGroundShadow(name, [&sprite]() { return sprite.getGlobalBounds(); }, config)) {
        return false;
    }
    m_reflections[name].targetSprite = &sprite;
    return true;
}

bool ReflectionsSystem::addGroundShadow(const std::string& name, sf::Shape& shape, const ShadowConfig& config) {
    return addGroundShadow(name, [&shape]() { return shape.getGlobalBounds(); }, config);
}

bool ReflectionsSystem::addGroundShadow(const std::string& name, std::function<sf::FloatRect()> boundsGetter, const ShadowConfig& config) {
    if (m_reflections.find(name) != m_reflections.end()) {
        WIN_LOG_WARNING("Ground shadow already exists: " + name);
        return false;
    }

    ReflectionData data;
    data.name = name;
    data.boundsGetter = std::move(boundsGetter);
    data.active = true;
    data.isGroundShadow = true;
    data.shadowConfig = config;
    data.shadow.setConfig(config);
    data.config.type = ReflectionType::Ground;
    data.config.opacity = config.opacity;

    m_reflections[name] = std::move(data);
    updateShadow(m_reflections[name]);
    WIN_LOG_INFO("Ground shadow added: " + name);
    return true;
}

void ReflectionsSystem::addGroundShadow(const std::string& name, sf::Sprite& sprite, float radius, float opacity) {
    ShadowConfig config;
    config.radius = radius;
    config.opacity = opacity;
    addGroundShadow(name, sprite, config);
}

void ReflectionsSystem::updateGroundShadow(const std::string& name, const ShadowConfig& config) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.shadowConfig = config;
        it->second.shadow.setConfig(config);
        it->second.config.opacity = config.opacity;
        WIN_LOG_DEBUG("Ground shadow updated: " + name);
    }
}

void ReflectionsSystem::removeGroundShadow(const std::string& name) {
    removeReflection(name);
}

void ReflectionsSystem::setShadowRadius(const std::string& name, float radius) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.shadowConfig.radius = radius;
        it->second.shadow.setRadius(radius);
    }
}

void ReflectionsSystem::setShadowOpacity(const std::string& name, float opacity) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.shadowConfig.opacity = opacity;
        it->second.shadow.setOpacity(opacity);
        it->second.config.opacity = opacity;
    }
}

void ReflectionsSystem::setShadowColor(const std::string& name, const sf::Color& color) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.shadowConfig.color = color;
        it->second.shadow.setColor(color);
    }
}

void ReflectionsSystem::setShadowOffset(const std::string& name, const sf::Vector2f& offset) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.shadowConfig.offset = offset;
        it->second.shadow.setOffset(offset);
    }
}

void ReflectionsSystem::setShadowScale(const std::string& name, float x, float y) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.shadowConfig.scaleX = x;
        it->second.shadowConfig.scaleY = y;
        it->second.shadow.setShadowScale(x, y);
    }
}

void ReflectionsSystem::setShadowSoftness(const std::string& name, float softness) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.shadowConfig.softness = softness;
        it->second.shadow.setSoftness(softness);
    }
}

void ReflectionsSystem::setShadowSkew(const std::string& name, float skewX) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.shadowConfig.skewX = skewX;
        it->second.shadow.setSkew(skewX);
    }
}

// =========================================================
// CONFIGURATION RAPIDE
// =========================================================

void ReflectionsSystem::setGroundShadow(const std::string& name) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.type = ReflectionType::Ground;
        it->second.config.opacity = 0.45f;
        it->second.config.blur = 0.35f;
        it->second.config.yOffset = 0.f;
        it->second.config.scale = 1.f;
        it->second.config.scaleY = 0.45f;
        it->second.config.skewX = 0.35f;
        it->second.config.flipY = true;
        it->second.config.fadeStrength = 0.7f;
        it->second.config.tint = sf::Color(0, 0, 0, 160);
    }
}

void ReflectionsSystem::setWaterReflection(const std::string& name) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.type = ReflectionType::Water;
        it->second.config.opacity = 0.45f;
        it->second.config.blur = 0.4f;
        it->second.config.waveAmplitude = 0.55f;
        it->second.config.waveSpeed = 2.f;
        it->second.config.fadeStrength = 0.85f;
        it->second.config.fadePower = 1.25f;
    }
}

void ReflectionsSystem::setMirrorReflection(const std::string& name) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.type = ReflectionType::Mirror;
        it->second.config.opacity = 0.65f;
        it->second.config.blur = 0.f;
        it->second.config.scale = 1.f;
        it->second.config.scaleY = 1.f;
        it->second.config.fadeStrength = 0.7f;
    }
}

void ReflectionsSystem::setGlowReflection(const std::string& name) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.type = ReflectionType::Glow;
        it->second.config.opacity = 0.6f;
        it->second.config.glowIntensity = 0.85f;
        it->second.config.blur = 0.75f;
        it->second.config.fadeStrength = 0.65f;
    }
}

// =========================================================
// CONFIGURATION AVANCÉE
// =========================================================

void ReflectionsSystem::setBlur(const std::string& name, float amount) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.blur = amount;
    }
}

void ReflectionsSystem::setOpacity(const std::string& name, float opacity) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.opacity = opacity;
    }
}

void ReflectionsSystem::setWaveAmplitude(const std::string& name, float amplitude) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.waveAmplitude = amplitude;
    }
}

void ReflectionsSystem::setGlowIntensity(const std::string& name, float intensity) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.glowIntensity = intensity;
    }
}

void ReflectionsSystem::setTint(const std::string& name, const sf::Color& tint) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.tint = tint;
    }
}

void ReflectionsSystem::setOffset(const std::string& name, const sf::Vector2f& offset) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.offset = offset;
    }
}

void ReflectionsSystem::setRotation(const std::string& name, float rotation) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.rotation = rotation;
    }
}

void ReflectionsSystem::setFade(const std::string& name, float strength, float power) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.fadeStrength = strength;
        it->second.config.fadePower = power;
    }
}

void ReflectionsSystem::setSkew(const std::string& name, float skewX) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.skewX = skewX;
    }
}

void ReflectionsSystem::setScale(const std::string& name, float scaleX, float scaleY) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.config.scale = scaleX;
        it->second.config.scaleY = scaleY;
    }
}

// =========================================================
// CALLBACKS PERSONNALISÉS
// =========================================================

void ReflectionsSystem::setCustomUpdate(const std::string& name, std::function<void(ReflectionData&, float)> callback) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.onUpdate = callback;
    }
}

void ReflectionsSystem::setCustomRender(const std::string& name, std::function<void(ReflectionData&, sf::RenderWindow&)> callback) {
    auto it = m_reflections.find(name);
    if (it != m_reflections.end()) {
        it->second.onRender = callback;
    }
}

// =========================================================
// MISE À JOUR (PING-PONG ZERO ALLOCATION)
// =========================================================

void ReflectionsSystem::updateReflectionTexture(ReflectionData& data) {
    const sf::Drawable* drawable = data.targetDrawable ? data.targetDrawable : static_cast<const sf::Drawable*>(data.targetSprite);
    if (!drawable || !data.active || !data.reflectionTexture) return;

    if (!m_scratchTexture || m_scratchTexture->getSize() != m_screenSize) {
        m_scratchTexture = std::make_unique<sf::RenderTexture>();
        if (!m_scratchTexture->resize(m_screenSize)) return;
        m_scratchTexture->setSmooth(true);
    }
    if (!m_globalReflectionTexture || m_globalReflectionTexture->getSize() != m_screenSize) {
        m_globalReflectionTexture = std::make_unique<sf::RenderTexture>();
        if (!m_globalReflectionTexture->resize(m_screenSize)) return;
        m_globalReflectionTexture->setSmooth(true);
    }

    sf::FloatRect bounds({0.f, 0.f}, {100.f, 100.f});
    if (data.boundsGetter) {
        bounds = data.boundsGetter();
    } else if (data.targetSprite) {
        bounds = data.targetSprite->getGlobalBounds();
    }

    // 1. Dessiner le Drawable dans m_scratchTexture (en respectant la vue si active)
    float groundY = bounds.position.y + bounds.size.y + data.config.yOffset;
    float centerX = bounds.position.x + bounds.size.x * 0.5f;

    sf::View logicalView(sf::FloatRect({0.f, 0.f}, {
        static_cast<float>(m_logicalSize.x),
        static_cast<float>(m_logicalSize.y)
    }));
    if (m_hasCustomView) {
        m_scratchTexture->setView(m_view);
        sf::Vector2i mappedPivot = m_scratchTexture->mapCoordsToPixel({centerX, groundY});
        centerX = static_cast<float>(mappedPivot.x) / std::max(0.01f, m_resolutionScale);
        groundY = static_cast<float>(mappedPivot.y) / std::max(0.01f, m_resolutionScale);
    } else {
        m_scratchTexture->setView(logicalView);
    }
    m_scratchTexture->clear(sf::Color::Transparent);
    m_scratchTexture->draw(*drawable);
    m_scratchTexture->display();
    m_scratchTexture->setView(m_scratchTexture->getDefaultView());

    // 2. Dessiner sa version réfléchie autour du bord inférieur (groundY)

    sf::Transform mirrorTransform;
    mirrorTransform.translate(data.config.offset);
    mirrorTransform.translate({centerX, groundY});
    if (std::abs(data.config.skewX) > 0.0001f) {
        sf::Transform skewMat(
            1.f, -data.config.skewX, 0.f,
            0.f, 1.f, 0.f,
            0.f, 0.f, 1.f
        );
        mirrorTransform *= skewMat;
    }
    if (data.config.rotation != 0.f) {
        mirrorTransform.rotate(sf::degrees(data.config.rotation));
    }
    float sy = data.config.scale * data.config.scaleY;
    mirrorTransform.scale({data.config.scale, data.config.flipY ? -sy : sy});
    mirrorTransform.translate({-centerX, -groundY});

    data.reflectionTexture->setView(logicalView);
    data.reflectionTexture->clear(sf::Color::Transparent);
    sf::Sprite scratchSprite(m_scratchTexture->getTexture());
    scratchSprite.setScale({1.f / m_resolutionScale, 1.f / m_resolutionScale});
    scratchSprite.setColor(data.config.tint);
    sf::RenderStates states;
    states.transform = mirrorTransform;
    data.reflectionTexture->draw(scratchSprite, states);
    data.reflectionTexture->display();
    data.reflectionTexture->setView(data.reflectionTexture->getDefaultView());

    // 3. Chaîne de post-traitement en ping-pong entre data.reflectionTexture et m_globalReflectionTexture (0 allocation)
    bool inGlobal = false;
    auto getSrc = [&]() -> sf::RenderTexture& {
        return inGlobal ? *m_globalReflectionTexture : *data.reflectionTexture;
    };
    auto getDst = [&]() -> sf::RenderTexture& {
        return inGlobal ? *data.reflectionTexture : *m_globalReflectionTexture;
    };

    float reflHeight = std::max(1.f, bounds.size.y * std::abs(sy));
    if (m_fadeShaderReady && (data.config.fadeStrength > 0.001f || data.config.clipBelowGround)) {
        applyFade(getSrc().getTexture(), getDst(),
                  (groundY + data.config.offset.y) * m_resolutionScale,
                  reflHeight * m_resolutionScale,
                  data.config.fadeStrength, data.config.fadePower, data.config.clipBelowGround);
        inGlobal = !inGlobal;
    }

    if (data.config.blur > 0.001f && m_shadersReady) {
        applyBlur(getSrc().getTexture(), getDst(), data.config.blur);
        inGlobal = !inGlobal;
    }

    if (data.config.waveAmplitude > 0.001f && m_shadersReady) {
        applyWave(getSrc().getTexture(), getDst(), data.config.waveAmplitude, data.config.waveSpeed, m_globalTime);
        inGlobal = !inGlobal;
    }

    if (data.config.glowIntensity > 0.001f && m_shadersReady) {
        applyGlow(getSrc().getTexture(), getDst(), data.config.glowIntensity);
        inGlobal = !inGlobal;
    }

    if (inGlobal) {
        data.reflectionTexture->clear(sf::Color::Transparent);
        sf::Sprite copySprite(m_globalReflectionTexture->getTexture());
        data.reflectionTexture->draw(copySprite, sf::BlendNone);
        data.reflectionTexture->display();
    }

    if (data.reflectionSprite) {
        data.reflectionSprite->setTexture(data.reflectionTexture->getTexture(), true);
        data.reflectionSprite->setPosition({0.f, 0.f});
        data.reflectionSprite->setScale({1.f / m_resolutionScale, 1.f / m_resolutionScale});
        uint8_t alpha = static_cast<uint8_t>(std::max(0.f, std::min(1.f, data.config.opacity * m_globalOpacity)) * 255.f);
        data.reflectionSprite->setColor(sf::Color(255, 255, 255, alpha));
    }

    if (m_onReflectionUpdated && data.reflectionSprite) {
        m_onReflectionUpdated(data.name, *data.reflectionSprite);
    }
}

void ReflectionsSystem::updateShadow(ReflectionData& data) {
    if (!data.active) return;
    sf::FloatRect bounds({0.f, 0.f}, {0.f, 0.f});
    if (data.boundsGetter) {
        bounds = data.boundsGetter();
    } else if (data.targetSprite) {
        bounds = data.targetSprite->getGlobalBounds();
    } else {
        return;
    }

    sf::Vector2f footPos{bounds.position.x + bounds.size.x * 0.5f, bounds.position.y + bounds.size.y};
    data.shadow.setPosition(footPos + data.shadowConfig.offset);
    data.shadow.setShadowScale(data.shadowConfig.scaleX, data.shadowConfig.scaleY);

    if (m_onShadowUpdated) {
        m_onShadowUpdated(data.name, data.shadow);
    }
}

void ReflectionsSystem::applyBlur(const sf::Texture& source, sf::RenderTexture& target, float amount) {
    sf::Vector2u sz = source.getSize();
    sf::Glsl::Vec2 texel(
        1.f / static_cast<float>(std::max(1u, sz.x)),
        1.f / static_cast<float>(std::max(1u, sz.y)));

    // Passe 1 : horizontale vers m_scratchTexture (7 taps au lieu de 49)
    m_scratchTexture->setView(m_scratchTexture->getDefaultView());
    m_scratchTexture->clear(sf::Color::Transparent);
    m_blurShader.setUniform("u_texture", source);
    m_blurShader.setUniform("u_amount", amount);
    m_blurShader.setUniform("u_texelSize", texel);
    m_blurShader.setUniform("u_dir", sf::Glsl::Vec2(1.f, 0.f));
    sf::Sprite s1(source);
    sf::RenderStates rs(&m_blurShader);
    rs.blendMode = sf::BlendNone;
    m_scratchTexture->draw(s1, rs);
    m_scratchTexture->display();

    // Passe 2 : verticale vers target (7 taps)
    target.setView(target.getDefaultView());
    target.clear(sf::Color::Transparent);
    m_blurShader.setUniform("u_texture", m_scratchTexture->getTexture());
    m_blurShader.setUniform("u_dir", sf::Glsl::Vec2(0.f, 1.f));
    sf::Sprite s2(m_scratchTexture->getTexture());
    target.draw(s2, rs);
    target.display();
}

void ReflectionsSystem::applyWave(const sf::Texture& source, sf::RenderTexture& target, float amplitude, float speed, float time) {
    target.setView(target.getDefaultView());
    target.clear(sf::Color::Transparent);
    m_waveShader.setUniform("u_texture", source);
    m_waveShader.setUniform("u_amplitude", amplitude);
    m_waveShader.setUniform("u_speed", speed);
    m_waveShader.setUniform("u_time", time);
    sf::Sprite sprite(source);
    sf::RenderStates rs(&m_waveShader);
    rs.blendMode = sf::BlendNone;
    target.draw(sprite, rs);
    target.display();
}

void ReflectionsSystem::applyGlow(const sf::Texture& source, sf::RenderTexture& target, float intensity) {
    target.setView(target.getDefaultView());
    target.clear(sf::Color::Transparent);
    m_glowShader.setUniform("u_texture", source);
    m_glowShader.setUniform("u_intensity", intensity);
    sf::Sprite sprite(source);
    sf::RenderStates rs(&m_glowShader);
    rs.blendMode = sf::BlendNone;
    target.draw(sprite, rs);
    target.display();
}

void ReflectionsSystem::applyFade(const sf::Texture& source, sf::RenderTexture& target, float groundY, float reflectionHeight,
                                  float fadeStrength, float fadePower, bool clipAbove) {
    target.setView(target.getDefaultView());
    target.clear(sf::Color::Transparent);
    m_fadeShader.setUniform("u_texture", source);
    m_fadeShader.setUniform("u_groundY", groundY);
    m_fadeShader.setUniform("u_reflHeight", reflectionHeight);
    m_fadeShader.setUniform("u_fadeStrength", fadeStrength);
    m_fadeShader.setUniform("u_fadePower", fadePower);
    m_fadeShader.setUniform("u_clipAbove", clipAbove ? 1.f : 0.f);
    sf::Sprite sprite(source);
    sf::RenderStates rs(&m_fadeShader);
    rs.blendMode = sf::BlendNone;
    target.draw(sprite, rs);
    target.display();
}

// =========================================================
// UPDATE & RENDER
// =========================================================

void ReflectionsSystem::update(float dt) {
    float scaledDt = dt * m_timeScale;
    m_globalTime += scaledDt;

    for (auto& pair : m_reflections) {
        ReflectionData& data = pair.second;
        if (!data.active) continue;

        if (data.isGroundShadow) {
            if (data.shadowConfig.dynamic) {
                updateShadow(data);
            }
        } else if (data.config.dynamic) {
            updateReflectionTexture(data);
        }

        if (data.onUpdate) {
            data.onUpdate(data, scaledDt);
        }

        data.time += scaledDt;
    }
}

void ReflectionsSystem::render(sf::RenderWindow& window) {
    if (!m_enabled) return;

    renderShadows(window);
    renderReflections(window);
}

void ReflectionsSystem::renderShadows(sf::RenderWindow& window) {
    for (auto& pair : m_reflections) {
        ReflectionData& data = pair.second;
        if (!data.active) continue;

        if (data.isGroundShadow) {
            if (data.onRender) {
                data.onRender(data, window);
            } else {
                window.draw(data.shadow);
            }
        } else if (data.config.type == ReflectionType::Ground && data.reflectionSprite) {
            window.draw(*data.reflectionSprite);
        }
    }
}

void ReflectionsSystem::renderReflections(sf::RenderWindow& window) {
    sf::View savedView = window.getView();
    if (m_hasCustomView) {
        sf::View screenView(sf::FloatRect({0.f, 0.f}, {static_cast<float>(m_logicalSize.x), static_cast<float>(m_logicalSize.y)}));
        screenView.setViewport(savedView.getViewport());
        window.setView(screenView);
    }

    for (auto& pair : m_reflections) {
        ReflectionData& data = pair.second;
        if (!data.active || data.isGroundShadow) continue;

        if (data.config.type != ReflectionType::Ground && data.reflectionSprite) {
            if (data.onRender) {
                data.onRender(data, window);
            } else {
                window.draw(*data.reflectionSprite);
            }
        }
    }

    if (m_hasCustomView) {
        window.setView(savedView);
    }
}

// =========================================================
// STATISTIQUES
// =========================================================

size_t ReflectionsSystem::getShadowCount() const {
    size_t count = 0;
    for (const auto& pair : m_reflections) {
        if (pair.second.isGroundShadow || pair.second.config.type == ReflectionType::Ground) {
            count++;
        }
    }
    return count;
}

void ReflectionsSystem::printStats() const {
    WIN_LOG_INFO("=== ReflectionsSystem Stats ===");
    WIN_LOG_INFO("Total elements: " + std::to_string(m_reflections.size()));
    WIN_LOG_INFO("Shadows: " + std::to_string(getShadowCount()));
    WIN_LOG_INFO("Reflections: " + std::to_string(m_reflections.size() - getShadowCount()));
    WIN_LOG_INFO("Screen size: " + std::to_string(m_screenSize.x) + "x" + std::to_string(m_screenSize.y));
    WIN_LOG_INFO("Shaders ready: " + std::string(m_shadersReady ? "Yes" : "No"));
    WIN_LOG_INFO("Fade shader ready: " + std::string(m_fadeShaderReady ? "Yes" : "No"));
    WIN_LOG_INFO("Enabled: " + std::string(m_enabled ? "Yes" : "No"));
    WIN_LOG_INFO("Global opacity: " + std::to_string(m_globalOpacity));
    WIN_LOG_INFO("Time scale: " + std::to_string(m_timeScale));
    WIN_LOG_INFO("==============================");
}

} // namespace Effects
} // namespace win