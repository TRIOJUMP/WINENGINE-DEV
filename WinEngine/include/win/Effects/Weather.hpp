#pragma once
#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <vector>
#include <string>
#include <functional>
#include <unordered_map>
#include <random>
#include <memory>

namespace win {
class AudioManager;
namespace Effects {

// Types de météo
enum class WeatherType {
    None,
    Rain,
    Snow,
    Fog,
    Storm,
    Sandstorm,
    Hail,
    HeatWave,
    Aurora,
    LeafFall,
    Dust,
    Bubble,
    Stars,
    Ash,
    CherryBlossom,
    Fireflies,
    MeteorShower,
    Spore,
    BloodRain,
    Confetti,
    AcidRain,
    Custom
};

// Configuration des particules météo (renommé pour éviter conflit avec ParticleSystem)
struct WeatherParticleConfig {
    // Taille
    float minSize = 2.f;
    float maxSize = 6.f;
    bool sizeRandom = true;

    // Couleur
    sf::Color startColor = sf::Color::White;
    sf::Color endColor = sf::Color::Transparent;
    bool useRandomColor = false;
    sf::Color minColor = sf::Color::White;
    sf::Color maxColor = sf::Color::White;

    // Texture (optionnelle)
    sf::Texture* texture = nullptr;
    bool useTexture = false;
    std::vector<sf::Texture*> animationFrames;

    // Comportement
    float gravity = 0.f;
    float windAffect = 1.f;
    bool rotate = false;
    float minRotationSpeed = -90.f;
    float maxRotationSpeed = 90.f;
    bool fadeOut = true;
    bool bounce = false;
    float bounceDamping = 0.5f;

    // Émission
    float emissionRate = 100.f;
    int maxParticles = 500;
    float particleLifetime = 2.f;
    float minLifetime = 1.f;
    float maxLifetime = 3.f;

    // Zone d'émission
    enum class EmissionShape { Point, Circle, Rectangle, Line };
    EmissionShape shape = EmissionShape::Rectangle;
    sf::Vector2f shapeSize = {1920, 100};
    float shapeRadius = 100.f;
};

// Configuration des éclairs
struct LightningConfig {
    bool enabled = true;
    float minInterval = 3.f;
    float maxInterval = 8.f;
    float flashDuration = 0.15f;
    float flashIntensity = 0.8f;
    bool useRandomInterval = true;
    bool playThunderSound = true;
    float thunderDelay = 0.5f;
    std::string thunderSoundFile = "";
};

// Configuration des sons
struct WeatherSoundConfig {
    bool enabled = true;
    float volume = 50.f;
    bool loop = true;
    float fadeInDuration = 1.f;
    float fadeOutDuration = 1.f;
    std::string soundFile = "";
    std::vector<std::string> randomSounds;
};

// Particule météo
struct WeatherParticle {
    sf::Vector2f position;
    sf::Vector2f velocity;
    sf::Color color;
    float size = 2.f;
    float lifetime = 1.f;
    float maxLifetime = 1.f;
    float rotation = 0.f;
    float rotationSpeed = 0.f;
    sf::Texture* texture = nullptr;
    int currentFrame = 0;
    float frameTimer = 0.f;
    bool animated = false;
};

// Effet météo personnalisé
struct CustomWeather {
    std::string name;
    bool active = false;
    WeatherParticleConfig config;
    std::function<void(float dt, sf::Vector2u screenSize,
                       sf::Vector2f wind, float intensity,
                       std::vector<WeatherParticle>& particles,
                       WeatherParticleConfig& config)> updateFunc;
    std::function<void(sf::RenderWindow&,
                       const std::vector<WeatherParticle>&,
                       const WeatherParticleConfig&)> renderFunc;
};

class Weather {
private:
    sf::Vector2u m_screenSize;
    sf::Vector2f m_worldCenter;
    float m_resolutionScale = 1.0f;
    WeatherType m_current = WeatherType::None;
    WeatherType m_next = WeatherType::None;
    float m_intensity = 1.f;
    float m_nextIntensity = 1.f;
    sf::Vector2f m_wind = {0.f, 0.f};
    float m_time = 0.f;

    // Transition
    bool m_transitioning = false;
    float m_transitionTime = 0.f;
    float m_transitionMax = 1.f;
    float m_transitionStartIntensity = 1.f;
    std::function<void()> m_onTransitionComplete;

    // Particules
    std::vector<WeatherParticle> m_particles;
    int m_maxParticles = 500;

    // Configurations
    std::unordered_map<WeatherType, WeatherParticleConfig> m_particleConfigs;

    // Configuration active
    WeatherParticleConfig m_currentConfig;
    WeatherParticleConfig m_nextConfig;

    // Fog
    sf::RectangleShape m_fogRect;
    float m_fogAlpha = 0.f;
    sf::Color m_fogColor = {200, 200, 200, 120};

    // Effets visuels spéciaux
    sf::Shader m_heatWaveShader;
    bool m_heatWaveShaderReady = false;
    sf::RenderTexture m_heatWaveTexture;
    sf::Texture m_heatCaptureTex;

    // Éclairs
    LightningConfig m_lightningConfig;
    float m_lightningTimer = 0.f;
    float m_lightningFlash = 0.f;
    sf::RectangleShape m_lightningRect;
    std::mt19937 m_rng;
    std::uniform_real_distribution<float> m_dist;

    // Sons
    std::unique_ptr<sf::Sound> m_rainSoundPlayer;
    std::unique_ptr<sf::Sound> m_windSoundPlayer;
    std::unique_ptr<sf::Sound> m_thunderSoundPlayer;
    sf::SoundBuffer m_rainBuffer;
    sf::SoundBuffer m_windBuffer;
    sf::SoundBuffer m_thunderBuffer;

    WeatherSoundConfig m_rainSound;
    WeatherSoundConfig m_windSound;
    WeatherSoundConfig m_thunderSound;
    bool m_soundsLoaded = false;
    win::AudioManager* m_audioManager = nullptr;
    std::string m_rainSoundName    = "weather_rain";
    std::string m_windSoundName    = "weather_wind";
    std::string m_thunderSoundName = "weather_thunder";
    bool m_rainLoaded    = false;
    bool m_windLoaded    = false;
    bool m_thunderLoaded = false;

    // Textures personnalisées
    std::unordered_map<std::string, sf::Texture> m_particleTextures;
    std::vector<sf::Texture*> m_defaultSnowTextures;
    std::vector<sf::Texture*> m_defaultLeafTextures;
    std::vector<sf::Texture*> m_defaultStarTextures;

    // Custom
    std::unordered_map<std::string, CustomWeather> m_customEffects;
    std::string m_activeCustom = "";

    // Méthodes internes
    void initDefaultConfigs();
    void initParticleTextures();
    void initHeatWaveShader();

    WeatherParticle spawnParticle(const WeatherParticleConfig& config);
    void updateParticles(float dt, const WeatherParticleConfig& config);

    // Update helpers
    void updateRain(float dt);
    void updateSnow(float dt);
    void updateFog(float dt);
    void updateStorm(float dt);
    void updateSandstorm(float dt);
    void updateHail(float dt);
    void updateHeatWaveEffect(float dt);
    void updateAurora(float dt);
    void updateLeafFall(float dt);
    void updateDust(float dt);
    void updateBubble(float dt);
    void updateStars(float dt);
    void updateAsh(float dt);
    void updateCherryBlossom(float dt);
    void updateFireflies(float dt);
    void updateMeteorShower(float dt);
    void updateSpore(float dt);
    void updateBloodRain(float dt);
    void updateConfetti(float dt);
    void updateAcidRain(float dt);
    void updateSounds(float dt);
    void updateLightning(float dt);

    // Render helpers
    void renderRain(sf::RenderWindow& window);
    void renderSnow(sf::RenderWindow& window);
    void renderFog(sf::RenderWindow& window);
    void renderStorm(sf::RenderWindow& window);
    void renderSandstorm(sf::RenderWindow& window);
    void renderHail(sf::RenderWindow& window);
    void renderHeatWave(sf::RenderWindow& window);
    void renderAurora(sf::RenderWindow& window);
    void renderLeafFall(sf::RenderWindow& window);
    void renderDust(sf::RenderWindow& window);
    void renderBubble(sf::RenderWindow& window);
    void renderStars(sf::RenderWindow& window);
    void renderAsh(sf::RenderWindow& window);
    void renderCherryBlossom(sf::RenderWindow& window);
    void renderFireflies(sf::RenderWindow& window);
    void renderMeteorShower(sf::RenderWindow& window);
    void renderSpore(sf::RenderWindow& window);
    void renderConfetti(sf::RenderWindow& window);

public:
    Weather();
    ~Weather();

    void init(unsigned int width, unsigned int height);
    void setWorldCenter(const sf::Vector2f& center);
    void setResolutionScale(float scale);
    float getResolutionScale() const { return m_resolutionScale; }

    void setWeather(WeatherType type, float intensity = 1.f);
    void clearWeather();
    void transitionTo(WeatherType type, float duration,
                      float intensity = 1.f,
                      std::function<void()> onComplete = nullptr);

    // Configuration des particules
    void setParticleConfig(WeatherType type, const WeatherParticleConfig& config);
    WeatherParticleConfig& getParticleConfig(WeatherType type);
    void loadParticleTexture(const std::string& name, const std::string& filePath);
    void setWeatherTexture(WeatherType type, sf::Texture& texture);
    void setWeatherAnimationFrames(WeatherType type, const std::vector<sf::Texture*>& frames);

    // Configuration générale
    void setIntensity(float intensity);
    void setWind(const sf::Vector2f& wind);
    void setFogColor(const sf::Color& color);
    void setFogIntensity(float intensity);
    void setMaxParticles(int max);
    float getIntensity() const;
    sf::Vector2f getWind() const;
    WeatherType getCurrent() const;
    bool isTransitioning() const;

    // Configuration des éclairs
    void setLightningConfig(const LightningConfig& config);
    LightningConfig& getLightningConfig();
    void setLightningEnabled(bool enabled);
    void setLightningInterval(float minSeconds, float maxSeconds);
    void setLightningFlashDuration(float duration);
    void forceLightning();

    // Configuration des sons (AudioManager ou fallback SFML)
    void setAudioManager(win::AudioManager& audioManager);
    void setWeatherSoundNames(const std::string& rainName,
                              const std::string& windName,
                              const std::string& thunderName);
    bool loadRainSound(const std::string& filePath);
    bool loadWindSound(const std::string& filePath);
    bool loadThunderSound(const std::string& filePath);
    void setRainVolume(float volume);
    void setWindVolume(float volume);
    void setThunderVolume(float volume);
    void setSoundsEnabled(bool enabled);

    // Custom
    void addCustomWeather(const std::string& name,
        std::function<void(float dt, sf::Vector2u screenSize,
                           sf::Vector2f wind, float intensity,
                           std::vector<WeatherParticle>& particles,
                           WeatherParticleConfig& config)> updateFunc,
        std::function<void(sf::RenderWindow&,
                           const std::vector<WeatherParticle>&,
                           const WeatherParticleConfig&)> renderFunc);
    void setCustomWeather(const std::string& name, float intensity = 1.f);
    void removeCustomWeather(const std::string& name);

    void update(float dt);
    void render(sf::RenderWindow& window);
};

} // namespace Effects
} // namespace win