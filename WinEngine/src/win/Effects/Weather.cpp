#include <win/Effects/Weather.hpp>
#include <win/Audio/AudioManager.hpp>
#include <cmath>
#include <cstdlib>
#include <random>
#include <chrono>
#include <algorithm>

namespace win {
namespace Effects {

namespace {
const char* s_heatWaveFrag = R"(
#version 120
uniform sampler2D u_texture;
uniform float u_time;
uniform float u_intensity;

void main() {
    vec2 uv = gl_TexCoord[0].xy;
    float wave1 = sin(uv.y * 45.0 + u_time * 4.5) * 0.0025;
    float wave2 = cos(uv.x * 30.0 - u_time * 3.2) * 0.0015;
    vec2 offset = vec2(wave1 + wave2, sin(uv.x * 20.0 + u_time * 2.5) * 0.001) * u_intensity;
    vec4 col = texture2D(u_texture, clamp(uv + offset, 0.001, 0.999));
    // Leger halo chaud dore
    col.rgb += vec3(0.06, 0.025, 0.0) * u_intensity * (0.5 + 0.5 * sin(uv.y * 10.0 + u_time * 2.0));
    gl_FragColor = col;
}
)";
} // namespace

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR
// =========================================================

Weather::Weather()
    : m_rng(static_cast<unsigned int>(std::chrono::steady_clock::now().time_since_epoch().count())),
      m_dist(0.0f, 1.0f) {
    m_lightningRect.setFillColor(sf::Color::Transparent);
    m_fogRect.setFillColor(sf::Color::Transparent);
    initDefaultConfigs();
    initParticleTextures();
}

Weather::~Weather() {
    if (m_audioManager) {
        if (m_rainLoaded) m_audioManager->stop(m_rainSoundName);
        if (m_windLoaded) m_audioManager->stop(m_windSoundName);
    }
    if (m_rainSoundPlayer) m_rainSoundPlayer->stop();
    if (m_windSoundPlayer) m_windSoundPlayer->stop();
    if (m_thunderSoundPlayer) m_thunderSoundPlayer->stop();
}

// =========================================================
// INITIALISATION
// =========================================================

void Weather::init(unsigned int width, unsigned int height) {
    m_screenSize = {std::max(1u, width), std::max(1u, height)};
    m_worldCenter = {0.f, 0.f};

    m_fogRect.setSize({(float)m_screenSize.x, (float)m_screenSize.y});
    m_fogRect.setPosition({0.f, 0.f});
    m_fogRect.setFillColor(sf::Color::Transparent);

    m_lightningRect.setSize({(float)m_screenSize.x, (float)m_screenSize.y});
    m_lightningRect.setPosition({0.f, 0.f});
    m_lightningRect.setFillColor(sf::Color::Transparent);

    initHeatWaveShader();
}

void Weather::setWorldCenter(const sf::Vector2f& center) {
    m_worldCenter = center;
}

void Weather::setResolutionScale(float scale) {
    m_resolutionScale = std::max(0.25f, std::min(2.0f, scale));
}

void Weather::initHeatWaveShader() {
    if (sf::Shader::isAvailable()) {
        m_heatWaveShaderReady = m_heatWaveShader.loadFromMemory(s_heatWaveFrag, sf::Shader::Type::Fragment);
    }
}

// =========================================================
// INITIALISATION DES CONFIGURATIONS PAR DÉFAUT
// =========================================================

void Weather::initDefaultConfigs() {
    // Configuration Neige
    WeatherParticleConfig snowConfig;
    snowConfig.minSize = 2.f;
    snowConfig.maxSize = 6.f;
    snowConfig.startColor = sf::Color(255, 255, 255, 220);
    snowConfig.endColor = sf::Color(255, 255, 255, 0);
    snowConfig.gravity = 45.f;
    snowConfig.windAffect = 0.5f;
    snowConfig.rotate = true;
    snowConfig.minRotationSpeed = -45.f;
    snowConfig.maxRotationSpeed = 45.f;
    snowConfig.emissionRate = 120.f;
    snowConfig.maxParticles = 300;
    snowConfig.minLifetime = 4.f;
    snowConfig.maxLifetime = 8.f;
    snowConfig.shape = WeatherParticleConfig::EmissionShape::Rectangle;
    snowConfig.shapeSize = {2000, 100};
    m_particleConfigs[WeatherType::Snow] = snowConfig;

    // Configuration Pluie
    WeatherParticleConfig rainConfig;
    rainConfig.minSize = 1.f;
    rainConfig.maxSize = 3.f;
    rainConfig.startColor = sf::Color(180, 200, 255, 200);
    rainConfig.endColor = sf::Color(180, 200, 255, 40);
    rainConfig.gravity = 650.f;
    rainConfig.windAffect = 0.8f;
    rainConfig.emissionRate = 250.f;
    rainConfig.maxParticles = 500;
    rainConfig.minLifetime = 1.2f;
    rainConfig.maxLifetime = 2.2f;
    m_particleConfigs[WeatherType::Rain] = rainConfig;

    // Configuration Orage (pluie dense)
    WeatherParticleConfig stormConfig = rainConfig;
    stormConfig.gravity = 820.f;
    stormConfig.emissionRate = 380.f;
    stormConfig.maxParticles = 600;
    m_particleConfigs[WeatherType::Storm] = stormConfig;

    // Configuration Grêle
    WeatherParticleConfig hailConfig;
    hailConfig.minSize = 4.f;
    hailConfig.maxSize = 10.f;
    hailConfig.startColor = sf::Color(200, 220, 255, 255);
    hailConfig.endColor = sf::Color(150, 180, 220, 100);
    hailConfig.gravity = 800.f;
    hailConfig.windAffect = 0.3f;
    hailConfig.bounce = true;
    hailConfig.bounceDamping = 0.6f;
    hailConfig.emissionRate = 80.f;
    hailConfig.maxParticles = 180;
    hailConfig.minLifetime = 1.5f;
    hailConfig.maxLifetime = 3.f;
    m_particleConfigs[WeatherType::Hail] = hailConfig;

    // Configuration Bulles
    WeatherParticleConfig bubbleConfig;
    bubbleConfig.minSize = 6.f;
    bubbleConfig.maxSize = 18.f;
    bubbleConfig.startColor = sf::Color(150, 210, 255, 190);
    bubbleConfig.endColor = sf::Color(100, 170, 230, 0);
    bubbleConfig.gravity = -120.f;
    bubbleConfig.windAffect = 0.5f;
    bubbleConfig.rotate = true;
    bubbleConfig.minRotationSpeed = -30.f;
    bubbleConfig.maxRotationSpeed = 30.f;
    bubbleConfig.emissionRate = 45.f;
    bubbleConfig.maxParticles = 200;
    bubbleConfig.minLifetime = 4.f;
    bubbleConfig.maxLifetime = 7.f;
    m_particleConfigs[WeatherType::Bubble] = bubbleConfig;

    // Configuration Étoiles
    WeatherParticleConfig starConfig;
    starConfig.minSize = 3.f;
    starConfig.maxSize = 8.f;
    starConfig.startColor = sf::Color(255, 255, 200, 255);
    starConfig.endColor = sf::Color(255, 200, 100, 0);
    starConfig.gravity = 15.f;
    starConfig.windAffect = 0.2f;
    starConfig.rotate = true;
    starConfig.emissionRate = 60.f;
    starConfig.maxParticles = 180;
    starConfig.minLifetime = 3.f;
    starConfig.maxLifetime = 6.f;
    m_particleConfigs[WeatherType::Stars] = starConfig;

    // Configuration Tempête de sable
    WeatherParticleConfig sandConfig;
    sandConfig.minSize = 2.f;
    sandConfig.maxSize = 5.f;
    sandConfig.startColor = sf::Color(210, 180, 100, 200);
    sandConfig.endColor = sf::Color(210, 180, 100, 0);
    sandConfig.gravity = 120.f;
    sandConfig.windAffect = 1.6f;
    sandConfig.emissionRate = 260.f;
    sandConfig.maxParticles = 400;
    sandConfig.minLifetime = 1.5f;
    sandConfig.maxLifetime = 3.f;
    m_particleConfigs[WeatherType::Sandstorm] = sandConfig;

    // Configuration Feuilles mortes (LeafFall)
    WeatherParticleConfig leafConfig;
    leafConfig.minSize = 7.f;
    leafConfig.maxSize = 14.f;
    leafConfig.useRandomColor = true;
    leafConfig.minColor = sf::Color(190, 90, 30, 230);
    leafConfig.maxColor = sf::Color(245, 190, 50, 230);
    leafConfig.startColor = sf::Color(220, 130, 40, 230);
    leafConfig.endColor = sf::Color(180, 80, 20, 0);
    leafConfig.gravity = 60.f;
    leafConfig.windAffect = 1.2f;
    leafConfig.rotate = true;
    leafConfig.minRotationSpeed = -120.f;
    leafConfig.maxRotationSpeed = 120.f;
    leafConfig.emissionRate = 45.f;
    leafConfig.maxParticles = 150;
    leafConfig.minLifetime = 5.f;
    leafConfig.maxLifetime = 9.f;
    m_particleConfigs[WeatherType::LeafFall] = leafConfig;

    // Configuration Poussière (Dust)
    WeatherParticleConfig dustConfig;
    dustConfig.minSize = 1.5f;
    dustConfig.maxSize = 4.5f;
    dustConfig.startColor = sf::Color(235, 220, 185, 160);
    dustConfig.endColor = sf::Color(235, 220, 185, 0);
    dustConfig.gravity = -15.f;
    dustConfig.windAffect = 0.7f;
    dustConfig.emissionRate = 90.f;
    dustConfig.maxParticles = 240;
    dustConfig.minLifetime = 4.f;
    dustConfig.maxLifetime = 8.f;
    m_particleConfigs[WeatherType::Dust] = dustConfig;

    // Configuration Cendres / Braises (Ash)
    WeatherParticleConfig ashConfig;
    ashConfig.minSize = 2.f;
    ashConfig.maxSize = 5.5f;
    ashConfig.useRandomColor = true;
    ashConfig.minColor = sf::Color(255, 80, 20, 220);
    ashConfig.maxColor = sf::Color(255, 190, 60, 230);
    ashConfig.startColor = sf::Color(255, 120, 30, 230);
    ashConfig.endColor = sf::Color(80, 20, 10, 0);
    ashConfig.gravity = -65.f;
    ashConfig.windAffect = 1.1f;
    ashConfig.emissionRate = 120.f;
    ashConfig.maxParticles = 260;
    ashConfig.minLifetime = 2.5f;
    ashConfig.maxLifetime = 5.5f;
    m_particleConfigs[WeatherType::Ash] = ashConfig;

    // Configuration Pétales de Cerisier (CherryBlossom)
    WeatherParticleConfig sakuraConfig;
    sakuraConfig.minSize = 5.f;
    sakuraConfig.maxSize = 11.f;
    sakuraConfig.useRandomColor = true;
    sakuraConfig.minColor = sf::Color(255, 175, 205, 230);
    sakuraConfig.maxColor = sf::Color(255, 225, 240, 240);
    sakuraConfig.startColor = sf::Color(255, 190, 215, 235);
    sakuraConfig.endColor = sf::Color(255, 160, 195, 0);
    sakuraConfig.gravity = 42.f;
    sakuraConfig.windAffect = 1.4f;
    sakuraConfig.rotate = true;
    sakuraConfig.minRotationSpeed = -90.f;
    sakuraConfig.maxRotationSpeed = 90.f;
    sakuraConfig.emissionRate = 55.f;
    sakuraConfig.maxParticles = 180;
    sakuraConfig.minLifetime = 6.f;
    sakuraConfig.maxLifetime = 10.f;
    m_particleConfigs[WeatherType::CherryBlossom] = sakuraConfig;

    // Configuration Lucioles (Fireflies)
    WeatherParticleConfig fireflyConfig;
    fireflyConfig.minSize = 3.f;
    fireflyConfig.maxSize = 6.5f;
    fireflyConfig.useRandomColor = true;
    fireflyConfig.minColor = sf::Color(160, 255, 90, 220);
    fireflyConfig.maxColor = sf::Color(255, 240, 100, 240);
    fireflyConfig.startColor = sf::Color(210, 255, 100, 230);
    fireflyConfig.endColor = sf::Color(210, 255, 100, 0);
    fireflyConfig.gravity = 0.f;
    fireflyConfig.windAffect = 0.35f;
    fireflyConfig.emissionRate = 40.f;
    fireflyConfig.maxParticles = 140;
    fireflyConfig.minLifetime = 3.5f;
    fireflyConfig.maxLifetime = 6.5f;
    m_particleConfigs[WeatherType::Fireflies] = fireflyConfig;

    // Configuration Pluie de Météores (MeteorShower)
    WeatherParticleConfig meteorConfig;
    meteorConfig.minSize = 2.5f;
    meteorConfig.maxSize = 5.f;
    meteorConfig.useRandomColor = true;
    meteorConfig.minColor = sf::Color(130, 220, 255, 255);
    meteorConfig.maxColor = sf::Color(255, 200, 140, 255);
    meteorConfig.startColor = sf::Color(200, 240, 255, 255);
    meteorConfig.endColor = sf::Color(100, 160, 255, 0);
    meteorConfig.gravity = 0.f;
    meteorConfig.windAffect = 0.2f;
    meteorConfig.emissionRate = 18.f;
    meteorConfig.maxParticles = 65;
    meteorConfig.minLifetime = 0.7f;
    meteorConfig.maxLifetime = 1.5f;
    m_particleConfigs[WeatherType::MeteorShower] = meteorConfig;

    // Configuration Spores magiques
    WeatherParticleConfig sporeConfig;
    sporeConfig.minSize = 4.f; sporeConfig.maxSize = 10.f;
    sporeConfig.startColor = sf::Color(140, 255, 190, 220);
    sporeConfig.endColor = sf::Color(80, 180, 255, 0);
    sporeConfig.gravity = -18.f; sporeConfig.windAffect = 0.4f;
    sporeConfig.emissionRate = 45.f; sporeConfig.maxParticles = 140;
    sporeConfig.minLifetime = 4.f; sporeConfig.maxLifetime = 8.f;
    m_particleConfigs[WeatherType::Spore] = sporeConfig;

    // Configuration Pluie de sang
    WeatherParticleConfig bloodConfig;
    bloodConfig.minSize = 1.5f; bloodConfig.maxSize = 3.5f;
    bloodConfig.startColor = sf::Color(210, 20, 35, 220);
    bloodConfig.endColor = sf::Color(110, 0, 10, 40);
    bloodConfig.gravity = 720.f; bloodConfig.windAffect = 0.6f;
    bloodConfig.emissionRate = 260.f; bloodConfig.maxParticles = 500;
    bloodConfig.minLifetime = 1.2f; bloodConfig.maxLifetime = 2.2f;
    m_particleConfigs[WeatherType::BloodRain] = bloodConfig;

    // Configuration Confettis
    WeatherParticleConfig confettiConfig;
    confettiConfig.minSize = 6.f; confettiConfig.maxSize = 12.f;
    confettiConfig.useRandomColor = true;
    confettiConfig.minColor = sf::Color(80, 120, 80, 240);
    confettiConfig.maxColor = sf::Color(255, 255, 255, 240);
    confettiConfig.gravity = 130.f; confettiConfig.windAffect = 0.9f;
    confettiConfig.rotate = true;
    confettiConfig.minRotationSpeed = -240.f; confettiConfig.maxRotationSpeed = 240.f;
    confettiConfig.emissionRate = 90.f; confettiConfig.maxParticles = 240;
    confettiConfig.minLifetime = 4.f; confettiConfig.maxLifetime = 7.f;
    m_particleConfigs[WeatherType::Confetti] = confettiConfig;

    // Configuration Pluie acide
    WeatherParticleConfig acidConfig = bloodConfig;
    acidConfig.startColor = sf::Color(130, 255, 60, 220);
    acidConfig.endColor = sf::Color(40, 180, 30, 40);
    m_particleConfigs[WeatherType::AcidRain] = acidConfig;
}

void Weather::initParticleTextures() {
}

// =========================================================
// CONFIGURATION
// =========================================================

void Weather::setParticleConfig(WeatherType type, const WeatherParticleConfig& config) {
    m_particleConfigs[type] = config;
}

WeatherParticleConfig& Weather::getParticleConfig(WeatherType type) {
    return m_particleConfigs[type];
}

void Weather::loadParticleTexture(const std::string& name, const std::string& filePath) {
    sf::Texture texture;
    if (texture.loadFromFile(filePath)) {
        m_particleTextures[name] = std::move(texture);
    }
}

void Weather::setWeatherTexture(WeatherType type, sf::Texture& texture) {
    auto& config = m_particleConfigs[type];
    config.texture = &texture;
    config.useTexture = true;
}

void Weather::setWeatherAnimationFrames(WeatherType type, const std::vector<sf::Texture*>& frames) {
    auto& config = m_particleConfigs[type];
    config.animationFrames = frames;
    config.useTexture = true;
}

void Weather::setIntensity(float intensity) {
    m_intensity = std::max(0.f, std::min(1.f, intensity));
    if (m_soundsLoaded) {
        float volume = 20.f + m_intensity * 60.f;
        if (m_audioManager) {
            if (m_rainLoaded) m_audioManager->setVolume(m_rainSoundName, volume / 100.f);
            if (m_windLoaded) m_audioManager->setVolume(m_windSoundName, volume / 100.f);
        } else {
            if (m_rainSoundPlayer) m_rainSoundPlayer->setVolume(volume);
            if (m_windSoundPlayer) m_windSoundPlayer->setVolume(volume);
        }
    }
}

void Weather::setWind(const sf::Vector2f& wind) { m_wind = wind; }
void Weather::setFogColor(const sf::Color& color) { m_fogColor = color; }
void Weather::setFogIntensity(float intensity) {
    m_fogColor.a = static_cast<uint8_t>(std::max(0.f, std::min(1.f, intensity)) * 255.f);
}
void Weather::setMaxParticles(int max) { m_maxParticles = std::max(1, max); }
float Weather::getIntensity() const { return m_intensity; }
sf::Vector2f Weather::getWind() const { return m_wind; }
WeatherType Weather::getCurrent() const { return m_current; }
bool Weather::isTransitioning() const { return m_transitioning; }

// =========================================================
// SPAWN PARTICULE
// =========================================================

WeatherParticle Weather::spawnParticle(const WeatherParticleConfig& config) {
    WeatherParticle p;
    float worldW = static_cast<float>(m_screenSize.x);
    float worldH = static_cast<float>(m_screenSize.y);

    // Pour les bulles qui montent (gravity < 0) ou poussières/feuilles, couvrir toute la zone utile
    float spawnTop = m_worldCenter.y - worldH * 0.5f;
    if (config.gravity < 0.f) {
        spawnTop = m_worldCenter.y + worldH * 0.45f;
    }

    switch (config.shape) {
        case WeatherParticleConfig::EmissionShape::Point:
            p.position = m_worldCenter;
            break;
        case WeatherParticleConfig::EmissionShape::Circle: {
            float angle = m_dist(m_rng) * 2.f * 3.14159265f;
            float radius = m_dist(m_rng) * config.shapeRadius;
            p.position = {
                m_worldCenter.x + std::cos(angle) * radius,
                spawnTop + std::sin(angle) * radius
            };
            break;
        }
        case WeatherParticleConfig::EmissionShape::Line:
            p.position = {
                m_worldCenter.x + (m_dist(m_rng) - 0.5f) * config.shapeSize.x,
                spawnTop
            };
            break;
        case WeatherParticleConfig::EmissionShape::Rectangle:
        default: {
            float spanX = (config.shapeSize.x > 0.f) ? config.shapeSize.x : worldW;
            float spanY = (config.shapeSize.y > 0.f) ? config.shapeSize.y : 100.f;
            if (m_current == WeatherType::Dust || m_current == WeatherType::Stars) {
                spanX = worldW;
                spanY = worldH;
                spawnTop = m_worldCenter.y - worldH * 0.5f;
            }
            p.position = {
                m_worldCenter.x + m_dist(m_rng) * spanX - spanX * 0.5f,
                spawnTop + m_dist(m_rng) * spanY
            };
            break;
        }
    }

    if (config.sizeRandom) {
        p.size = config.minSize + m_dist(m_rng) * (config.maxSize - config.minSize);
    } else {
        p.size = config.minSize;
    }

    if (config.useRandomColor) {
        p.color = sf::Color(
            static_cast<uint8_t>(config.minColor.r + m_dist(m_rng) * (config.maxColor.r - config.minColor.r)),
            static_cast<uint8_t>(config.minColor.g + m_dist(m_rng) * (config.maxColor.g - config.minColor.g)),
            static_cast<uint8_t>(config.minColor.b + m_dist(m_rng) * (config.maxColor.b - config.minColor.b)),
            static_cast<uint8_t>(config.minColor.a + m_dist(m_rng) * (config.maxColor.a - config.minColor.a))
        );
    } else {
        p.color = config.startColor;
    }

    float angle = (m_dist(m_rng) - 0.5f) * 3.14159265f * 0.5f;
    float speed = 50.f + m_dist(m_rng) * 100.f;
    p.velocity = {
        m_wind.x * config.windAffect + std::sin(angle) * speed,
        config.gravity + std::cos(angle) * speed * (config.gravity < 0.f ? -0.4f : 1.f)
    };

    if (config.rotate) {
        p.rotationSpeed = config.minRotationSpeed + m_dist(m_rng) * (config.maxRotationSpeed - config.minRotationSpeed);
    }

    if (config.useTexture && config.texture) {
        p.texture = config.texture;
    }
    if (!config.animationFrames.empty()) {
        p.texture = config.animationFrames[0];
        p.animated = true;
    }

    p.lifetime = config.minLifetime + m_dist(m_rng) * (config.maxLifetime - config.minLifetime);
    p.maxLifetime = std::max(0.05f, p.lifetime);

    return p;
}

void Weather::updateParticles(float dt, const WeatherParticleConfig& config) {
    int targetCount = static_cast<int>(config.emissionRate * m_intensity);
    targetCount = std::min(targetCount, std::min(config.maxParticles, m_maxParticles));

    while (static_cast<int>(m_particles.size()) < targetCount) {
        m_particles.push_back(spawnParticle(config));
    }

    for (auto& p : m_particles) {
        p.position += p.velocity * dt;
        p.lifetime -= dt;

        if (m_current == WeatherType::LeafFall) {
            p.position.x += std::sin(m_time * 3.0f + p.rotation * 0.05f) * 45.f * dt;
        } else if (m_current == WeatherType::Dust) {
            p.position.x += std::cos(m_time * 1.5f + p.position.y * 0.02f) * 18.f * dt;
            p.position.y += std::sin(m_time * 1.8f + p.position.x * 0.02f) * 12.f * dt;
        }

        if (config.rotate) {
            p.rotation += p.rotationSpeed * dt;
        }

        if (p.animated && !config.animationFrames.empty()) {
            p.frameTimer += dt;
            if (p.frameTimer > 0.1f) {
                p.frameTimer = 0.f;
                p.currentFrame = (p.currentFrame + 1) % static_cast<int>(config.animationFrames.size());
                p.texture = config.animationFrames[p.currentFrame];
            }
        }

        if (config.bounce && p.position.y > m_worldCenter.y + m_screenSize.y / 2.f) {
            p.position.y = m_worldCenter.y + m_screenSize.y / 2.f;
            p.velocity.y = -p.velocity.y * config.bounceDamping;
            p.lifetime -= dt * 2.f;
        }

        if (config.fadeOut && !config.useRandomColor) {
            float t = std::max(0.f, std::min(1.f, 1.f - (p.lifetime / p.maxLifetime)));
            p.color = sf::Color(
                static_cast<uint8_t>(config.startColor.r + (config.endColor.r - config.startColor.r) * t),
                static_cast<uint8_t>(config.startColor.g + (config.endColor.g - config.startColor.g) * t),
                static_cast<uint8_t>(config.startColor.b + (config.endColor.b - config.startColor.b) * t),
                static_cast<uint8_t>(config.startColor.a + (config.endColor.a - config.startColor.a) * t)
            );
        } else if (config.fadeOut && config.useRandomColor) {
            float alphaRatio = std::max(0.f, std::min(1.f, p.lifetime / p.maxLifetime));
            p.color.a = static_cast<uint8_t>(230.f * alphaRatio);
        }
    }

    float worldW = static_cast<float>(m_screenSize.x);
    float worldH = static_cast<float>(m_screenSize.y);
    m_particles.erase(std::remove_if(m_particles.begin(), m_particles.end(),
        [&](const WeatherParticle& p) {
            return p.lifetime <= 0.f ||
                   p.position.x > m_worldCenter.x + worldW * 0.5f + 120.f ||
                   p.position.x < m_worldCenter.x - worldW * 0.5f - 120.f ||
                   p.position.y > m_worldCenter.y + worldH * 0.5f + 120.f ||
                   p.position.y < m_worldCenter.y - worldH * 0.5f - 150.f;
        }), m_particles.end());
}

// =========================================================
// UPDATE MÉTÉO
// =========================================================

void Weather::updateRain(float dt)      { updateParticles(dt, m_particleConfigs[WeatherType::Rain]); }
void Weather::updateSnow(float dt)      { updateParticles(dt, m_particleConfigs[WeatherType::Snow]); }
void Weather::updateSandstorm(float dt) { updateParticles(dt, m_particleConfigs[WeatherType::Sandstorm]); }
void Weather::updateHail(float dt)      { updateParticles(dt, m_particleConfigs[WeatherType::Hail]); }
void Weather::updateBubble(float dt)    { updateParticles(dt, m_particleConfigs[WeatherType::Bubble]); }
void Weather::updateStars(float dt)     { updateParticles(dt, m_particleConfigs[WeatherType::Stars]); }
void Weather::updateLeafFall(float dt)  { updateParticles(dt, m_particleConfigs[WeatherType::LeafFall]); }
void Weather::updateDust(float dt)      { updateParticles(dt, m_particleConfigs[WeatherType::Dust]); }

void Weather::updateFog(float dt) {
    float targetAlpha = m_fogColor.a * m_intensity;
    if (m_fogAlpha < targetAlpha) {
        m_fogAlpha = std::min(m_fogAlpha + dt * 50.f, targetAlpha);
    } else {
        m_fogAlpha = std::max(m_fogAlpha - dt * 50.f, targetAlpha);
    }
}

void Weather::updateStorm(float dt) {
    updateParticles(dt, m_particleConfigs[WeatherType::Storm]);
    updateLightning(dt);
}

void Weather::updateHeatWaveEffect(float /*dt*/) {}
void Weather::updateAurora(float /*dt*/) {}

// =========================================================
// UPDATE ÉCLAIRS
// =========================================================

void Weather::updateLightning(float dt) {
    if (m_current != WeatherType::Storm || !m_lightningConfig.enabled) return;

    if (m_lightningTimer > 0.f) {
        m_lightningTimer -= dt;
    }

    if (m_lightningFlash > 0.f) {
        m_lightningFlash -= dt;
        float intensity = std::max(0.f, m_lightningFlash / std::max(0.01f, m_lightningConfig.flashDuration));
        uint8_t alpha = static_cast<uint8_t>(intensity * 255.f * m_lightningConfig.flashIntensity);
        m_lightningRect.setFillColor(sf::Color(255, 255, 220, alpha));
    } else {
        m_lightningRect.setFillColor(sf::Color::Transparent);
    }

    if (m_lightningTimer <= 0.f && m_lightningFlash <= 0.f) {
        float interval = m_lightningConfig.useRandomInterval
            ? m_lightningConfig.minInterval + m_dist(m_rng) * (m_lightningConfig.maxInterval - m_lightningConfig.minInterval)
            : m_lightningConfig.minInterval;

        m_lightningTimer = interval;
        m_lightningFlash = m_lightningConfig.flashDuration;

        if (m_lightningConfig.playThunderSound && m_soundsLoaded) {
            if (m_audioManager && m_thunderLoaded) {
                m_audioManager->playSFX(m_thunderSoundName, m_thunderSound.volume / 100.f);
            } else if (m_thunderSoundPlayer) {
                m_thunderSoundPlayer->play();
            }
        }
    }
}

void Weather::setLightningConfig(const LightningConfig& config) { m_lightningConfig = config; }
LightningConfig& Weather::getLightningConfig() { return m_lightningConfig; }
void Weather::setLightningEnabled(bool enabled) { m_lightningConfig.enabled = enabled; }
void Weather::setLightningInterval(float minSeconds, float maxSeconds) {
    m_lightningConfig.minInterval = minSeconds;
    m_lightningConfig.maxInterval = maxSeconds;
    m_lightningConfig.useRandomInterval = true;
}
void Weather::setLightningFlashDuration(float duration) { m_lightningConfig.flashDuration = duration; }

void Weather::forceLightning() {
    if (m_current == WeatherType::Storm && m_lightningConfig.enabled) {
        m_lightningFlash = m_lightningConfig.flashDuration;
        m_lightningTimer = 0.f;
        if (m_lightningConfig.playThunderSound && m_soundsLoaded) {
            if (m_audioManager && m_thunderLoaded) {
                m_audioManager->playSFX(m_thunderSoundName, m_thunderSound.volume / 100.f);
            } else if (m_thunderSoundPlayer) {
                m_thunderSoundPlayer->play();
            }
        }
    }
}

// =========================================================
// SONS
// =========================================================

void Weather::setAudioManager(win::AudioManager& audioManager) {
    m_audioManager = &audioManager;
}

void Weather::setWeatherSoundNames(const std::string& rainName,
                                   const std::string& windName,
                                   const std::string& thunderName) {
    if (!rainName.empty())    m_rainSoundName    = rainName;
    if (!windName.empty())    m_windSoundName    = windName;
    if (!thunderName.empty()) m_thunderSoundName = thunderName;
    if (m_audioManager) {
        m_rainLoaded    = m_audioManager->isLoaded(m_rainSoundName);
        m_windLoaded    = m_audioManager->isLoaded(m_windSoundName);
        m_thunderLoaded = m_audioManager->isLoaded(m_thunderSoundName);
        m_soundsLoaded  = m_rainLoaded || m_windLoaded || m_thunderLoaded;
    }
}

void Weather::updateSounds(float dt) {
    if (!m_soundsLoaded) return;

    float targetVolume = 20.f + m_intensity * 60.f;

    if (m_current == WeatherType::Rain || m_current == WeatherType::Storm) {
        if (m_audioManager && m_rainLoaded) {
            float currentVol = m_audioManager->getSoundVolume(m_rainSoundName) * 100.f;
            float nextVol = currentVol + (targetVolume - currentVol) * std::min(1.f, dt * 2.f);
            m_audioManager->setVolume(m_rainSoundName, nextVol / 100.f);
        } else if (m_rainSoundPlayer) {
            float currentVol = m_rainSoundPlayer->getVolume();
            m_rainSoundPlayer->setVolume(currentVol + (targetVolume - currentVol) * std::min(1.f, dt * 2.f));
        }
    }

    if (m_current == WeatherType::Sandstorm) {
        if (m_audioManager && m_windLoaded) {
            float currentVol = m_audioManager->getSoundVolume(m_windSoundName) * 100.f;
            float nextVol = currentVol + (targetVolume - currentVol) * std::min(1.f, dt * 2.f);
            m_audioManager->setVolume(m_windSoundName, nextVol / 100.f);
        } else if (m_windSoundPlayer) {
            float currentVol = m_windSoundPlayer->getVolume();
            m_windSoundPlayer->setVolume(currentVol + (targetVolume - currentVol) * std::min(1.f, dt * 2.f));
        }
    }
}

bool Weather::loadRainSound(const std::string& filePath) {
    if (m_audioManager) {
        m_audioManager->loadSound(m_rainSoundName, filePath);
        m_rainLoaded = m_audioManager->isLoaded(m_rainSoundName);
        if (m_rainLoaded) m_soundsLoaded = true;
        return m_rainLoaded;
    }
    if (m_rainBuffer.loadFromFile(filePath)) {
        m_rainSoundPlayer = std::make_unique<sf::Sound>(m_rainBuffer);
        m_rainSoundPlayer->setLooping(true);
        m_rainSoundPlayer->setVolume(m_rainSound.volume);
        m_rainLoaded = true;
        m_soundsLoaded = true;
        return true;
    }
    return false;
}

bool Weather::loadWindSound(const std::string& filePath) {
    if (m_audioManager) {
        m_audioManager->loadSound(m_windSoundName, filePath);
        m_windLoaded = m_audioManager->isLoaded(m_windSoundName);
        if (m_windLoaded) m_soundsLoaded = true;
        return m_windLoaded;
    }
    if (m_windBuffer.loadFromFile(filePath)) {
        m_windSoundPlayer = std::make_unique<sf::Sound>(m_windBuffer);
        m_windSoundPlayer->setLooping(true);
        m_windSoundPlayer->setVolume(m_windSound.volume);
        m_windLoaded = true;
        m_soundsLoaded = true;
        return true;
    }
    return false;
}

bool Weather::loadThunderSound(const std::string& filePath) {
    if (m_audioManager) {
        m_audioManager->loadSound(m_thunderSoundName, filePath);
        m_thunderLoaded = m_audioManager->isLoaded(m_thunderSoundName);
        if (m_thunderLoaded) m_soundsLoaded = true;
        return m_thunderLoaded;
    }
    if (m_thunderBuffer.loadFromFile(filePath)) {
        m_thunderSoundPlayer = std::make_unique<sf::Sound>(m_thunderBuffer);
        m_thunderSoundPlayer->setLooping(false);
        m_thunderSoundPlayer->setVolume(m_thunderSound.volume);
        m_thunderLoaded = true;
        m_soundsLoaded = true;
        return true;
    }
    return false;
}

void Weather::setRainVolume(float volume) {
    m_rainSound.volume = std::max(0.f, std::min(100.f, volume));
    if (m_audioManager && m_rainLoaded) m_audioManager->setVolume(m_rainSoundName, m_rainSound.volume / 100.f);
    if (m_rainSoundPlayer) m_rainSoundPlayer->setVolume(m_rainSound.volume);
}

void Weather::setWindVolume(float volume) {
    m_windSound.volume = std::max(0.f, std::min(100.f, volume));
    if (m_audioManager && m_windLoaded) m_audioManager->setVolume(m_windSoundName, m_windSound.volume / 100.f);
    if (m_windSoundPlayer) m_windSoundPlayer->setVolume(m_windSound.volume);
}

void Weather::setThunderVolume(float volume) {
    m_thunderSound.volume = std::max(0.f, std::min(100.f, volume));
    if (m_audioManager && m_thunderLoaded) m_audioManager->setVolume(m_thunderSoundName, m_thunderSound.volume / 100.f);
    if (m_thunderSoundPlayer) m_thunderSoundPlayer->setVolume(m_thunderSound.volume);
}

void Weather::setSoundsEnabled(bool enabled) {
    m_rainSound.enabled = enabled;
    m_windSound.enabled = enabled;
    if (!enabled) {
        if (m_audioManager) {
            if (m_rainLoaded) m_audioManager->stop(m_rainSoundName);
            if (m_windLoaded) m_audioManager->stop(m_windSoundName);
        }
        if (m_rainSoundPlayer) m_rainSoundPlayer->stop();
        if (m_windSoundPlayer) m_windSoundPlayer->stop();
    }
}

// =========================================================
// MÉTÉO PRINCIPALE
// =========================================================

void Weather::setWeather(WeatherType type, float intensity) {
    m_current = type;
    m_intensity = std::max(0.f, std::min(1.f, intensity));
    m_activeCustom = "";
    m_particles.clear();

    auto it = m_particleConfigs.find(type);
    if (it != m_particleConfigs.end()) {
        m_currentConfig = it->second;
    }

    if (m_soundsLoaded && m_rainSound.enabled) {
        if (m_audioManager) {
            if (m_rainLoaded) m_audioManager->stop(m_rainSoundName);
            if (m_windLoaded) m_audioManager->stop(m_windSoundName);
            if ((type == WeatherType::Rain || type == WeatherType::Storm) && m_rainLoaded) {
                m_audioManager->play(m_rainSoundName, m_rainSound.volume / 100.f, true);
            }
            if (type == WeatherType::Sandstorm && m_windLoaded) {
                m_audioManager->play(m_windSoundName, m_windSound.volume / 100.f, true);
            }
        } else {
            if (m_rainSoundPlayer) m_rainSoundPlayer->stop();
            if (m_windSoundPlayer) m_windSoundPlayer->stop();

            if (type == WeatherType::Rain || type == WeatherType::Storm) {
                if (m_rainSoundPlayer) m_rainSoundPlayer->play();
            }
            if (type == WeatherType::Sandstorm) {
                if (m_windSoundPlayer) m_windSoundPlayer->play();
            }
        }
    }
}

void Weather::clearWeather() {
    m_current = WeatherType::None;
    m_particles.clear();
    m_fogAlpha = 0.f;
    m_lightningFlash = 0.f;
    m_activeCustom = "";

    if (m_soundsLoaded) {
        if (m_audioManager) {
            if (m_rainLoaded) m_audioManager->stop(m_rainSoundName);
            if (m_windLoaded) m_audioManager->stop(m_windSoundName);
        }
        if (m_rainSoundPlayer) m_rainSoundPlayer->stop();
        if (m_windSoundPlayer) m_windSoundPlayer->stop();
    }
}

void Weather::transitionTo(WeatherType type, float duration,
                           float intensity,
                           std::function<void()> onComplete) {
    m_next = type;
    m_nextIntensity = intensity;
    m_transitionMax = std::max(0.01f, duration);
    m_transitionTime = 0.f;
    m_transitionStartIntensity = m_intensity;
    m_transitioning = true;
    m_onTransitionComplete = onComplete;

    auto it = m_particleConfigs.find(type);
    if (it != m_particleConfigs.end()) {
        m_nextConfig = it->second;
    }
}

// =========================================================
// UPDATE PRINCIPAL
// =========================================================

void Weather::update(float dt) {
    m_time += dt;
    updateSounds(dt);

    if (m_transitioning) {
        m_transitionTime += dt;
        float t = m_transitionTime / m_transitionMax;
        if (t >= 1.f) {
            m_transitioning = false;
            m_current = m_next;
            m_intensity = m_nextIntensity;
            m_currentConfig = m_nextConfig;
            m_particles.clear();
            if (m_onTransitionComplete) m_onTransitionComplete();
        } else {
            m_intensity = m_transitionStartIntensity * (1.f - t) + m_nextIntensity * t;
        }
    }

    switch (m_current) {
        case WeatherType::Rain:      updateRain(dt); break;
        case WeatherType::Snow:      updateSnow(dt); break;
        case WeatherType::Fog:       updateFog(dt); break;
        case WeatherType::Storm:     updateStorm(dt); break;
        case WeatherType::Sandstorm: updateSandstorm(dt); break;
        case WeatherType::Hail:      updateHail(dt); break;
        case WeatherType::HeatWave:  updateHeatWaveEffect(dt); break;
        case WeatherType::Aurora:    updateAurora(dt); break;
        case WeatherType::LeafFall:  updateLeafFall(dt); break;
        case WeatherType::Dust:      updateDust(dt); break;
        case WeatherType::Bubble:        updateBubble(dt); break;
        case WeatherType::Stars:         updateStars(dt); break;
        case WeatherType::Ash:           updateAsh(dt); break;
        case WeatherType::CherryBlossom: updateCherryBlossom(dt); break;
        case WeatherType::Fireflies:     updateFireflies(dt); break;
        case WeatherType::MeteorShower:  updateMeteorShower(dt); break;
        case WeatherType::Spore:         updateSpore(dt); break;
        case WeatherType::BloodRain:     updateBloodRain(dt); break;
        case WeatherType::Confetti:      updateConfetti(dt); break;
        case WeatherType::AcidRain:      updateAcidRain(dt); break;
        case WeatherType::Custom:
            if (!m_activeCustom.empty() && m_customEffects.count(m_activeCustom)) {
                auto& cw = m_customEffects[m_activeCustom];
                if (cw.updateFunc) {
                    cw.updateFunc(dt, m_screenSize, m_wind, m_intensity, m_particles, cw.config);
                }
            }
            break;
        default:
            updateParticles(dt, m_currentConfig);
            break;
    }
}

// =========================================================
// RENDER (BATCHED VERTEX ARRAYS POUR 1 DRAW CALL PAR EFFET)
// =========================================================

void Weather::renderRain(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray lines(sf::PrimitiveType::Lines, m_particles.size() * 2);
    for (size_t i = 0; i < m_particles.size(); ++i) {
        const auto& p = m_particles[i];
        lines[i * 2].position = p.position;
        lines[i * 2].color = p.color;
        lines[i * 2 + 1].position = p.position - p.velocity * 0.045f;
        lines[i * 2 + 1].color = sf::Color(p.color.r, p.color.g, p.color.b, 0);
    }
    window.draw(lines);
}

void Weather::renderSnow(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        if (p.texture) {
            sf::Sprite sprite(*p.texture);
            auto texSz = sprite.getTexture().getSize();
            sprite.setOrigin({texSz.x * 0.5f, texSz.y * 0.5f});
            sprite.setPosition(p.position);
            sprite.setColor(p.color);
            float scale = p.size / static_cast<float>(std::max(1u, texSz.x));
            sprite.setScale({scale, scale});
            sprite.setRotation(sf::degrees(p.rotation));
            window.draw(sprite);
        } else {
            float r = p.size;
            sf::Vector2f c = p.position;
            sf::Color col = p.color;
            sf::Vector2f pts[6];
            for (int k = 0; k < 6; ++k) {
                float a = (k * 60.f + p.rotation) * 3.14159265f / 180.f;
                pts[k] = {c.x + std::cos(a) * r, c.y + std::sin(a) * r};
            }
            for (int k = 0; k < 6; ++k) {
                batch.append(sf::Vertex{c, col});
                batch.append(sf::Vertex{pts[k], col});
                batch.append(sf::Vertex{pts[(k + 1) % 6], col});
            }
        }
    }
    if (batch.getVertexCount() > 0) {
        window.draw(batch);
    }
}

void Weather::renderFog(sf::RenderWindow& window) {
    sf::Color fogColor = m_fogColor;
    fogColor.a = static_cast<uint8_t>(m_fogAlpha);
    m_fogRect.setFillColor(fogColor);
    m_fogRect.setPosition({m_worldCenter.x - m_screenSize.x / 2.f,
                           m_worldCenter.y - m_screenSize.y / 2.f});
    window.draw(m_fogRect);
}

void Weather::renderStorm(sf::RenderWindow& window) {
    renderRain(window);
    if (m_lightningFlash > 0.f) {
        m_lightningRect.setPosition({m_worldCenter.x - m_screenSize.x / 2.f,
                                      m_worldCenter.y - m_screenSize.y / 2.f});
        window.draw(m_lightningRect);
    }
}

void Weather::renderSandstorm(sf::RenderWindow& window) {
    sf::Color overlay = {210, 180, 100, static_cast<uint8_t>(60.f * m_intensity)};
    m_fogRect.setFillColor(overlay);
    m_fogRect.setPosition({m_worldCenter.x - m_screenSize.x / 2.f,
                           m_worldCenter.y - m_screenSize.y / 2.f});
    window.draw(m_fogRect);
    renderRain(window);
}

void Weather::renderHail(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        if (p.texture) {
            sf::Sprite sprite(*p.texture);
            auto texSz = sprite.getTexture().getSize();
            sprite.setOrigin({texSz.x * 0.5f, texSz.y * 0.5f});
            sprite.setPosition(p.position);
            sprite.setColor(p.color);
            float scale = p.size / static_cast<float>(std::max(1u, texSz.x));
            sprite.setScale({scale, scale});
            sprite.setRotation(sf::degrees(p.rotation));
            window.draw(sprite);
        } else {
            float hs = p.size * 0.5f;
            float rad = p.rotation * 3.14159265f / 180.f;
            float ca = std::cos(rad) * hs;
            float sa = std::sin(rad) * hs;
            sf::Vector2f p0{p.position.x - ca + sa, p.position.y - sa - ca};
            sf::Vector2f p1{p.position.x + ca + sa, p.position.y + sa - ca};
            sf::Vector2f p2{p.position.x + ca - sa, p.position.y + sa + ca};
            sf::Vector2f p3{p.position.x - ca - sa, p.position.y - sa + ca};
            batch.append(sf::Vertex{p0, p.color});
            batch.append(sf::Vertex{p1, p.color});
            batch.append(sf::Vertex{p2, p.color});
            batch.append(sf::Vertex{p0, p.color});
            batch.append(sf::Vertex{p2, p.color});
            batch.append(sf::Vertex{p3, p.color});
        }
    }
    if (batch.getVertexCount() > 0) {
        window.draw(batch);
    }
}

void Weather::renderBubble(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray ring(sf::PrimitiveType::Triangles);
    constexpr int segs = 14;
    for (const auto& p : m_particles) {
        float rOuter = p.size;
        float rInner = std::max(1.f, p.size - 2.f);
        sf::Color edge = p.color;
        sf::Color fill(p.color.r, p.color.g, p.color.b, static_cast<uint8_t>(p.color.a * 0.22f));
        for (int k = 0; k < segs; ++k) {
            float a0 = (k * 2.f * 3.14159265f) / segs;
            float a1 = ((k + 1) * 2.f * 3.14159265f) / segs;
            sf::Vector2f c0{std::cos(a0), std::sin(a0)};
            sf::Vector2f c1{std::cos(a1), std::sin(a1)};
            sf::Vector2f i0 = p.position + c0 * rInner;
            sf::Vector2f i1 = p.position + c1 * rInner;
            sf::Vector2f o0 = p.position + c0 * rOuter;
            sf::Vector2f o1 = p.position + c1 * rOuter;
            // Intérieur translucide
            ring.append(sf::Vertex{p.position, fill});
            ring.append(sf::Vertex{i0, fill});
            ring.append(sf::Vertex{i1, fill});
            // Contour bulle
            ring.append(sf::Vertex{i0, edge});
            ring.append(sf::Vertex{o0, edge});
            ring.append(sf::Vertex{o1, edge});
            ring.append(sf::Vertex{i0, edge});
            ring.append(sf::Vertex{o1, edge});
            ring.append(sf::Vertex{i1, edge});
        }
    }
    window.draw(ring);
}

void Weather::renderStars(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        if (p.texture) {
            sf::Sprite sprite(*p.texture);
            auto texSz = sprite.getTexture().getSize();
            sprite.setOrigin({texSz.x * 0.5f, texSz.y * 0.5f});
            sprite.setPosition(p.position);
            sprite.setColor(p.color);
            float scale = p.size / 20.f;
            sprite.setScale({scale, scale});
            sprite.setRotation(sf::degrees(p.rotation));
            window.draw(sprite);
        } else {
            // Étoile à 5 branches (10 sommets alternant rayon externe / interne)
            sf::Vector2f pts[10];
            for (int i = 0; i < 10; ++i) {
                float a = (i * 36.f + p.rotation) * 3.14159265f / 180.f;
                float r = (i % 2 == 0) ? p.size * 1.4f : p.size * 0.55f;
                pts[i] = {p.position.x + std::cos(a) * r, p.position.y + std::sin(a) * r};
            }
            for (int i = 0; i < 10; ++i) {
                batch.append(sf::Vertex{p.position, p.color});
                batch.append(sf::Vertex{pts[i], p.color});
                batch.append(sf::Vertex{pts[(i + 1) % 10], p.color});
            }
        }
    }
    if (batch.getVertexCount() > 0) {
        window.draw(batch);
    }
}

void Weather::renderHeatWave(sf::RenderWindow& window) {
    if (!m_heatWaveShaderReady) {
        sf::Color haze(255, 190, 90, static_cast<uint8_t>(45.f * m_intensity));
        m_fogRect.setFillColor(haze);
        m_fogRect.setPosition({m_worldCenter.x - m_screenSize.x / 2.f,
                               m_worldCenter.y - m_screenSize.y / 2.f});
        window.draw(m_fogRect);
        return;
    }

    sf::Vector2u ws = window.getSize();
    if (ws.x == 0 || ws.y == 0) return;

    if (m_heatCaptureTex.getSize() != ws) {
        (void)m_heatCaptureTex.resize(ws);
    }
    m_heatCaptureTex.update(window);

    sf::View savedView = window.getView();
    sf::View screenView(sf::FloatRect({0.f, 0.f}, {static_cast<float>(ws.x), static_cast<float>(ws.y)}));
    window.setView(screenView);

    sf::Sprite s(m_heatCaptureTex);
    m_heatWaveShader.setUniform("u_texture", m_heatCaptureTex);
    m_heatWaveShader.setUniform("u_time", m_time);
    m_heatWaveShader.setUniform("u_intensity", m_intensity);
    window.draw(s, &m_heatWaveShader);
    window.setView(savedView);
}

void Weather::renderAurora(sf::RenderWindow& window) {
    float left = m_worldCenter.x - m_screenSize.x * 0.5f;
    float top = m_worldCenter.y - m_screenSize.y * 0.5f;
    float w = static_cast<float>(m_screenSize.x);
    float h = static_cast<float>(m_screenSize.y);

    constexpr int cols = 48;
    for (int band = 0; band < 2; ++band) {
        sf::VertexArray strip(sf::PrimitiveType::TriangleStrip, (cols + 1) * 2);
        float baseY = top + h * (band == 0 ? 0.14f : 0.24f);
        float bandH = h * (band == 0 ? 0.22f : 0.18f);

        for (int i = 0; i <= cols; ++i) {
            float u = static_cast<float>(i) / cols;
            float x = left + u * w;
            float wave = std::sin(u * 8.0f + m_time * (0.9f + band * 0.4f) + band * 1.7f) * 35.f
                       + std::cos(u * 14.0f - m_time * 1.3f) * 16.f;
            float yTop = baseY + wave;
            float yBot = yTop + bandH + std::sin(u * 5.0f + m_time) * 25.f;

            float edgeFade = std::sin(u * 3.14159265f);
            uint8_t aMid = static_cast<uint8_t>(110.f * m_intensity * edgeFade);
            sf::Color cTop = (band == 0) ? sf::Color(40, 255, 160, 0) : sf::Color(130, 90, 255, 0);
            sf::Color cBot = (band == 0) ? sf::Color(60, 240, 200, aMid) : sf::Color(170, 80, 255, aMid);

            strip[i * 2].position = {x, yTop};
            strip[i * 2].color = cTop;
            strip[i * 2 + 1].position = {x, yBot};
            strip[i * 2 + 1].color = cBot;
        }
        window.draw(strip, sf::BlendAdd);
    }
}

void Weather::renderLeafFall(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        float rx = p.size * 0.7f;
        float ry = p.size * 0.35f;
        float rad = p.rotation * 3.14159265f / 180.f;
        float ca = std::cos(rad);
        float sa = std::sin(rad);
        auto rot = [&](float lx, float ly) -> sf::Vector2f {
            return {p.position.x + lx * ca - ly * sa, p.position.y + lx * sa + ly * ca};
        };
        // Losange de feuille
        sf::Vector2f top = rot(0.f, -ry);
        sf::Vector2f right = rot(rx, 0.f);
        sf::Vector2f bot = rot(0.f, ry);
        sf::Vector2f left = rot(-rx, 0.f);
        batch.append(sf::Vertex{top, p.color});
        batch.append(sf::Vertex{right, p.color});
        batch.append(sf::Vertex{bot, p.color});
        batch.append(sf::Vertex{top, p.color});
        batch.append(sf::Vertex{bot, p.color});
        batch.append(sf::Vertex{left, p.color});
    }
    window.draw(batch);
}

void Weather::renderDust(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        float r = p.size;
        sf::Color cCenter = p.color;
        sf::Color cEdge(p.color.r, p.color.g, p.color.b, 0);
        constexpr int segs = 6;
        for (int k = 0; k < segs; ++k) {
            float a0 = (k * 2.f * 3.14159265f) / segs;
            float a1 = ((k + 1) * 2.f * 3.14159265f) / segs;
            batch.append(sf::Vertex{p.position, cCenter});
            batch.append(sf::Vertex{p.position + sf::Vector2f{std::cos(a0) * r, std::sin(a0) * r}, cEdge});
            batch.append(sf::Vertex{p.position + sf::Vector2f{std::cos(a1) * r, std::sin(a1) * r}, cEdge});
        }
    }
    window.draw(batch);
}

// =========================================================
// RENDER PRINCIPAL
// =========================================================

void Weather::render(sf::RenderWindow& window) {
    if (m_current == WeatherType::None) return;

    switch (m_current) {
        case WeatherType::Rain:      renderRain(window); break;
        case WeatherType::Snow:      renderSnow(window); break;
        case WeatherType::Fog:       renderFog(window); break;
        case WeatherType::Storm:     renderStorm(window); break;
        case WeatherType::Sandstorm: renderSandstorm(window); break;
        case WeatherType::Hail:      renderHail(window); break;
        case WeatherType::HeatWave:  renderHeatWave(window); break;
        case WeatherType::Aurora:    renderAurora(window); break;
        case WeatherType::LeafFall:  renderLeafFall(window); break;
        case WeatherType::Dust:      renderDust(window); break;
        case WeatherType::Bubble:        renderBubble(window); break;
        case WeatherType::Stars:         renderStars(window); break;
        case WeatherType::Ash:           renderAsh(window); break;
        case WeatherType::CherryBlossom: renderCherryBlossom(window); break;
        case WeatherType::Fireflies:     renderFireflies(window); break;
        case WeatherType::MeteorShower:  renderMeteorShower(window); break;
        case WeatherType::Spore:         renderSpore(window); break;
        case WeatherType::BloodRain:     renderRain(window); break;
        case WeatherType::Confetti:      renderConfetti(window); break;
        case WeatherType::AcidRain:      renderRain(window); break;
        case WeatherType::Custom:
            if (!m_activeCustom.empty() && m_customEffects.count(m_activeCustom)) {
                const auto& cw = m_customEffects[m_activeCustom];
                if (cw.renderFunc) {
                    cw.renderFunc(window, m_particles, cw.config);
                }
            }
            break;
        default:
            renderSnow(window);
            break;
    }

    if (m_lightningFlash > 0.f && m_current != WeatherType::Storm) {
        m_lightningRect.setPosition({m_worldCenter.x - m_screenSize.x / 2.f,
                                      m_worldCenter.y - m_screenSize.y / 2.f});
        window.draw(m_lightningRect);
    }
}

// =========================================================
// CUSTOM
// =========================================================

void Weather::addCustomWeather(const std::string& name,
    std::function<void(float, sf::Vector2u, sf::Vector2f,
                       float, std::vector<WeatherParticle>&,
                       WeatherParticleConfig&)> updateFunc,
    std::function<void(sf::RenderWindow&,
                       const std::vector<WeatherParticle>&,
                       const WeatherParticleConfig&)> renderFunc) {
    CustomWeather cw;
    cw.name = name;
    cw.active = false;
    cw.updateFunc = updateFunc;
    cw.renderFunc = renderFunc;
    m_customEffects[name] = cw;
}

void Weather::setCustomWeather(const std::string& name, float intensity) {
    if (!m_customEffects.count(name)) return;
    m_current = WeatherType::Custom;
    m_intensity = intensity;
    m_activeCustom = name;
    m_particles.clear();
    m_customEffects[name].active = true;
}

void Weather::removeCustomWeather(const std::string& name) {
    m_customEffects.erase(name);
    if (m_activeCustom == name) {
        m_activeCustom = "";
        m_current = WeatherType::None;
    }
}


void Weather::updateAsh(float dt) {
    auto& cfg = m_particleConfigs[WeatherType::Ash];
    float halfW = m_screenSize.x * 0.5f;
    float halfH = m_screenSize.y * 0.5f;
    int target = static_cast<int>(cfg.maxParticles * m_intensity);
    int toSpawn = std::min(12, std::max(0, target - static_cast<int>(m_particles.size())));
    for (int i = 0; i < toSpawn; ++i) {
        WeatherParticle p = spawnParticle(cfg);
        p.position = {
            m_worldCenter.x - halfW + m_dist(m_rng) * m_screenSize.x,
            m_worldCenter.y + halfH + m_dist(m_rng) * 30.f
        };
        p.velocity = {m_wind.x * 0.8f + (m_dist(m_rng) - 0.5f) * 90.f, -70.f - m_dist(m_rng) * 110.f};
        m_particles.push_back(p);
    }
    for (auto it = m_particles.begin(); it != m_particles.end();) {
        it->lifetime -= dt;
        if (it->lifetime <= 0.f || it->position.y < m_worldCenter.y - halfH - 40.f) {
            it = m_particles.erase(it);
            continue;
        }
        float swirl = std::sin(m_time * 3.5f + it->position.y * 0.02f) * 45.f;
        it->position.x += (it->velocity.x + swirl) * dt;
        it->position.y += it->velocity.y * dt;
        float ratio = it->lifetime / std::max(0.01f, it->maxLifetime);
        it->color.a = static_cast<uint8_t>(std::clamp(ratio * 240.f, 0.f, 255.f));
        ++it;
    }
}

void Weather::updateCherryBlossom(float dt) {
    auto& cfg = m_particleConfigs[WeatherType::CherryBlossom];
    updateParticles(dt, cfg);
    for (auto& p : m_particles) {
        p.position.x += std::sin(m_time * 2.2f + p.maxLifetime * 5.f + p.position.y * 0.01f) * 45.f * dt;
    }
}

void Weather::updateFireflies(float dt) {
    auto& cfg = m_particleConfigs[WeatherType::Fireflies];
    float halfW = m_screenSize.x * 0.5f;
    float halfH = m_screenSize.y * 0.5f;
    int target = static_cast<int>(cfg.maxParticles * m_intensity);
    int toSpawn = std::min(6, std::max(0, target - static_cast<int>(m_particles.size())));
    for (int i = 0; i < toSpawn; ++i) {
        WeatherParticle p = spawnParticle(cfg);
        p.position = {
            m_worldCenter.x - halfW + m_dist(m_rng) * m_screenSize.x,
            m_worldCenter.y - halfH * 0.25f + m_dist(m_rng) * (m_screenSize.y * 0.72f)
        };
        p.velocity = {(m_dist(m_rng) - 0.5f) * 45.f, (m_dist(m_rng) - 0.5f) * 35.f};
        m_particles.push_back(p);
    }
    for (auto it = m_particles.begin(); it != m_particles.end();) {
        it->lifetime -= dt;
        if (it->lifetime <= 0.f) { it = m_particles.erase(it); continue; }
        it->position.x += (it->velocity.x + std::sin(m_time * 2.6f + it->maxLifetime * 7.f) * 28.f) * dt;
        it->position.y += (it->velocity.y + std::cos(m_time * 2.1f + it->maxLifetime * 5.f) * 22.f) * dt;
        float ratio = std::sin((it->lifetime / std::max(0.01f, it->maxLifetime)) * 3.14159265f);
        float pulse = 0.55f + 0.45f * std::sin(m_time * 6.f + it->maxLifetime * 11.f);
        it->color.a = static_cast<uint8_t>(std::clamp(ratio * pulse * 245.f, 0.f, 255.f));
        ++it;
    }
}

void Weather::updateMeteorShower(float dt) {
    auto& cfg = m_particleConfigs[WeatherType::MeteorShower];
    float halfW = m_screenSize.x * 0.5f;
    float halfH = m_screenSize.y * 0.5f;
    int target = static_cast<int>(cfg.maxParticles * m_intensity);
    if (static_cast<int>(m_particles.size()) < target && m_dist(m_rng) < dt * cfg.emissionRate * m_intensity) {
        WeatherParticle p = spawnParticle(cfg);
        p.position = {
            m_worldCenter.x - halfW * 0.6f + m_dist(m_rng) * (m_screenSize.x * 1.1f),
            m_worldCenter.y - halfH - 20.f
        };
        float speed = 950.f + m_dist(m_rng) * 650.f;
        p.velocity = {-speed * 0.85f + m_wind.x * 0.3f, speed * 0.58f};
        m_particles.push_back(p);
    }
    for (auto it = m_particles.begin(); it != m_particles.end();) {
        it->lifetime -= dt;
        if (it->lifetime <= 0.f || it->position.y > m_worldCenter.y + halfH + 80.f) {
            it = m_particles.erase(it);
            continue;
        }
        it->position += it->velocity * dt;
        float ratio = it->lifetime / std::max(0.01f, it->maxLifetime);
        it->color.a = static_cast<uint8_t>(std::clamp(ratio * 255.f, 0.f, 255.f));
        ++it;
    }
}

void Weather::renderAsh(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        float r = p.size;
        sf::Color cCenter = p.color;
        sf::Color cEdge(p.color.r, p.color.g, p.color.b, 0);
        constexpr int segs = 6;
        for (int k = 0; k < segs; ++k) {
            float a0 = (k * 2.f * 3.14159265f) / segs;
            float a1 = ((k + 1) * 2.f * 3.14159265f) / segs;
            batch.append(sf::Vertex{p.position, cCenter});
            batch.append(sf::Vertex{p.position + sf::Vector2f{std::cos(a0) * r, std::sin(a0) * r}, cEdge});
            batch.append(sf::Vertex{p.position + sf::Vector2f{std::cos(a1) * r, std::sin(a1) * r}, cEdge});
        }
    }
    window.draw(batch, sf::BlendAdd);
}

void Weather::renderCherryBlossom(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        float rx = p.size * 0.65f;
        float ry = p.size * 0.35f;
        float rad = p.rotation * 3.14159265f / 180.f;
        float ca = std::cos(rad), sa = std::sin(rad);
        auto rot = [&](float lx, float ly) -> sf::Vector2f {
            return {p.position.x + lx * ca - ly * sa, p.position.y + lx * sa + ly * ca};
        };
        sf::Vector2f p0 = rot(0.f, -ry);
        sf::Vector2f p1 = rot(rx, 0.f);
        sf::Vector2f p2 = rot(0.f, ry);
        sf::Vector2f p3 = rot(-rx, 0.f);
        batch.append(sf::Vertex{p0, p.color});
        batch.append(sf::Vertex{p1, p.color});
        batch.append(sf::Vertex{p2, p.color});
        batch.append(sf::Vertex{p0, p.color});
        batch.append(sf::Vertex{p2, p.color});
        batch.append(sf::Vertex{p3, p.color});
    }
    window.draw(batch);
}

void Weather::renderFireflies(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        float rOuter = p.size * 2.4f;
        float rCore  = p.size * 0.6f;
        sf::Color cCore(255, 255, 220, p.color.a);
        sf::Color cMid(p.color.r, p.color.g, p.color.b, static_cast<uint8_t>(p.color.a * 0.55f));
        sf::Color cEdge(p.color.r, p.color.g, p.color.b, 0);
        constexpr int segs = 8;
        for (int k = 0; k < segs; ++k) {
            float a0 = (k * 2.f * 3.14159265f) / segs;
            float a1 = ((k + 1) * 2.f * 3.14159265f) / segs;
            sf::Vector2f d0{std::cos(a0), std::sin(a0)};
            sf::Vector2f d1{std::cos(a1), std::sin(a1)};
            batch.append(sf::Vertex{p.position, cCore});
            batch.append(sf::Vertex{p.position + d0 * rCore, cMid});
            batch.append(sf::Vertex{p.position + d1 * rCore, cMid});
            batch.append(sf::Vertex{p.position + d0 * rCore, cMid});
            batch.append(sf::Vertex{p.position + d0 * rOuter, cEdge});
            batch.append(sf::Vertex{p.position + d1 * rOuter, cEdge});
            batch.append(sf::Vertex{p.position + d0 * rCore, cMid});
            batch.append(sf::Vertex{p.position + d1 * rOuter, cEdge});
            batch.append(sf::Vertex{p.position + d1 * rCore, cMid});
        }
    }
    window.draw(batch, sf::BlendAdd);
}

void Weather::renderMeteorShower(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        float len = std::sqrt(p.velocity.x * p.velocity.x + p.velocity.y * p.velocity.y);
        sf::Vector2f dir = (len > 0.001f) ? (p.velocity / len) : sf::Vector2f{-0.8f, 0.6f};
        sf::Vector2f perp{-dir.y, dir.x};
        sf::Vector2f tail = p.position - dir * (95.f + p.size * 14.f);
        float w = p.size * 0.9f;
        sf::Color cHead(255, 255, 255, p.color.a);
        sf::Color cTail(p.color.r, p.color.g, p.color.b, 0);

        batch.append(sf::Vertex{p.position + perp * w, cHead});
        batch.append(sf::Vertex{p.position - perp * w, cHead});
        batch.append(sf::Vertex{tail, cTail});
    }
    window.draw(batch, sf::BlendAdd);
}

void Weather::updateSpore(float dt) {
    auto& cfg = m_particleConfigs[WeatherType::Spore];
    float halfW = m_screenSize.x * 0.5f;
    float halfH = m_screenSize.y * 0.5f;
    int target = static_cast<int>(cfg.maxParticles * m_intensity);
    int toSpawn = std::min(6, std::max(0, target - static_cast<int>(m_particles.size())));
    for (int i = 0; i < toSpawn; ++i) {
        WeatherParticle p = spawnParticle(cfg);
        p.position = {m_worldCenter.x - halfW + m_dist(m_rng) * m_screenSize.x,
                      m_worldCenter.y - halfH + m_dist(m_rng) * m_screenSize.y};
        p.velocity = {(m_dist(m_rng) - 0.5f) * 28.f, -15.f - m_dist(m_rng) * 25.f};
        m_particles.push_back(p);
    }
    for (auto it = m_particles.begin(); it != m_particles.end();) {
        it->lifetime -= dt;
        if (it->lifetime <= 0.f) { it = m_particles.erase(it); continue; }
        it->position.x += (it->velocity.x + std::sin(m_time * 2.f + it->maxLifetime * 4.f) * 22.f) * dt;
        it->position.y += it->velocity.y * dt;
        float ratio = std::sin((it->lifetime / std::max(0.01f, it->maxLifetime)) * 3.14159265f);
        it->color.a = static_cast<uint8_t>(std::clamp(ratio * 220.f, 0.f, 255.f));
        ++it;
    }
}

void Weather::updateBloodRain(float dt) { updateParticles(dt, m_particleConfigs[WeatherType::BloodRain]); }
void Weather::updateAcidRain(float dt)  { updateParticles(dt, m_particleConfigs[WeatherType::AcidRain]); }
void Weather::updateConfetti(float dt) {
    updateParticles(dt, m_particleConfigs[WeatherType::Confetti]);
    for (auto& p : m_particles) {
        p.position.x += std::sin(m_time * 4.5f + p.rotation * 0.04f) * 55.f * dt;
    }
}

void Weather::renderSpore(sf::RenderWindow& window) {
    renderFireflies(window);
}

void Weather::renderConfetti(sf::RenderWindow& window) {
    if (m_particles.empty()) return;
    sf::VertexArray batch(sf::PrimitiveType::Triangles);
    for (const auto& p : m_particles) {
        float rx = p.size * 0.55f;
        float ry = p.size * 0.30f;
        float rad = p.rotation * 3.14159265f / 180.f;
        float ca = std::cos(rad), sa = std::sin(rad);
        auto rot = [&](float lx, float ly) -> sf::Vector2f {
            return {p.position.x + lx * ca - ly * sa, p.position.y + lx * sa + ly * ca};
        };
        sf::Vector2f p0 = rot(-rx, -ry), p1 = rot(rx, -ry), p2 = rot(rx, ry), p3 = rot(-rx, ry);
        batch.append(sf::Vertex{p0, p.color}); batch.append(sf::Vertex{p1, p.color}); batch.append(sf::Vertex{p2, p.color});
        batch.append(sf::Vertex{p0, p.color}); batch.append(sf::Vertex{p2, p.color}); batch.append(sf::Vertex{p3, p.color});
    }
    window.draw(batch);
}

} // namespace Effects
} // namespace win