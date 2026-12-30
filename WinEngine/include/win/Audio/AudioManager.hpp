// win/Audio/AudioManager.hpp
#pragma once

#include <string>
#include <cstdint>
#include <unordered_map>
#include <functional>
#include <memory>
#include <vector>
#include <mutex>
#include <atomic>
#include <thread>
#include <queue>
#include <filesystem>
#include <random>
#include <ctime>
#include <optional>
#include <chrono>
#include <array>
#include <deque>
#include <SFML/Graphics.hpp>

// Inclusion de miniaudio pour les types
#include "miniaudio.h"

// Forward declarations (déjà dans miniaudio)
struct ma_engine;
struct ma_sound;
struct ma_device;
struct ma_decoder;

namespace win {

// =========================================================
// CATÉGORIES DE SONS
// =========================================================
enum class SoundCategory {
    Master = 0,
    Music,
    SFX,
    Voice,
    UI,
    Ambient,
    Count
};

// =========================================================
// CONFIGURATION AUDIO
// =========================================================
struct AudioConfig {
    int sampleRate = 48000;
    int channels = 2;
    float masterVolume = 1.0f;
    float musicVolume = 0.7f;
    float sfxVolume = 1.0f;
    float voiceVolume = 1.0f;
    float uiVolume = 1.0f;
    float ambientVolume = 0.5f;
    int maxConcurrentSFX = 32;
    bool enableSpatialization = true;
    bool enableDoppler = true;
    float dopplerFactor = 1.0f;
    float speedOfSound = 343.3f;
    bool autoInitialize = true;

    std::string soundDirectory;
    std::string musicDirectory;
    std::vector<std::string> autoLoadExtensions = {".wav", ".ogg", ".flac", ".mp3"};
};

// =========================================================
// SON 3D
// =========================================================
struct Sound3DParams {
    float posX = 0, posY = 0, posZ = 0;
    float velX = 0, velY = 0, velZ = 0;
    float minDistance = 1.0f;
    float maxDistance = 50.0f;
    float rolloff = 1.0f;
    float coneInnerAngle = 360.0f;
    float coneOuterAngle = 360.0f;
    float coneOuterGain = 0.0f;
};

// =========================================================
// ENREGISTREMENT
// =========================================================
struct RecordingData {
    std::vector<float> samples;
    std::string fileName;
    int sampleRate = 48000;
    int channels = 2;
    bool isRecording = false;
    bool isPlaying = false;
    float duration = 0.f;
    std::function<void(const std::string&)> onRecordComplete;
    std::function<void(float)> onRecordProgress;
};

// =========================================================
// INFORMATION SUR UN SON
// =========================================================
struct SoundInfo {
    std::string name;
    SoundCategory category;
    bool loaded = false;
    bool playing = false;
    bool paused = false;
    bool looping = false;
    float volume = 1.0f;
    float pitch = 1.0f;
    float pan = 0.0f;
    float duration = 0.f;
    float position = 0.f;
    bool hasLoopPoints = false;
    float loopStart = 0.f;
    float loopEnd = 0.f;
};

// =========================================================
// EFFETS AUDIO
// =========================================================
enum class AudioEffectType {
    None,
    Lowpass,
    Highpass,
    Bandpass,
    Reverb,
    Delay,
    Echo,
    Flanger,
    Chorus,
    Underwater,
    Phone,
    Distortion,
    Tremolo,
    Bitcrusher,
    Robot,
    AutoWah,
    BassBoost
};

struct AudioEffectParams {
    AudioEffectType type = AudioEffectType::None;
    float mix = 0.5f;
    float param1 = 0.f;
    float param2 = 0.f;
    float param3 = 0.f;
};

// =========================================================
// FLUX PCM (videos, voix reseau, synthese...)
// Cree par AudioManager::createStream : suit le volume de sa categorie, pauseAll,
// stopAll / stopCategory et passe par le visualiseur, comme les autres sons.
// =========================================================
class AudioStream {
public:
    ~AudioStream();
    AudioStream(const AudioStream&) = delete;
    AudioStream& operator=(const AudioStream&) = delete;

    void push(const int16_t* samples, size_t valueCount);   // PCM 16 bits entrelace
    void play();
    void pause();
    void clear();                        // vide la file et remet playedSeconds() a zero
    void setVolume(float volume);        // 0..1, multiplie par le volume de la categorie

    double playedSeconds() const;        // son reellement consomme (horloge de synchro)
    double queuedSeconds() const;        // son encore en attente
    bool isSuspended() const;            // AudioManager::pauseAll() en cours
    bool isValid() const;                // false apres AudioManager::shutdown()
    SoundCategory category() const;

private:
    friend class AudioManager;
    struct Impl;
    AudioStream();
    std::unique_ptr<Impl> m_impl;
};

// =========================================================
// CLASS AUDIO MANAGER
// =========================================================
class AudioManager {
public:
    AudioManager();
    explicit AudioManager(const AudioConfig& config);
    ~AudioManager();

    // =========================================================
    // INITIALISATION
    // =========================================================
    bool initialize(const AudioConfig& config = AudioConfig());
    void shutdown();
    void update();
    bool isInitialized() const { return m_initialized; }

    // =========================================================
    // CONFIGURATION DES DOSSIERS
    // =========================================================
    void setSoundDirectory(const std::string& dir) { m_config.soundDirectory = dir; }
    void setMusicDirectory(const std::string& dir) { m_config.musicDirectory = dir; }
    const std::string& getSoundDirectory() const { return m_config.soundDirectory; }
    const std::string& getMusicDirectory() const { return m_config.musicDirectory; }

    // =========================================================
    // CHARGEMENT
    // =========================================================
    bool loadSound(const std::string& name, const std::string& filePath);
    bool loadMusic(const std::string& name, const std::string& filePath);
    void loadSoundAuto(const std::string& name);
    void loadMusicAuto(const std::string& name);
    void loadSoundFromMemory(const std::string& name, const float* data, size_t frameCount, int sampleRate, int channels);
    void scanDirectory(const std::string& directory, SoundCategory category = SoundCategory::SFX);
    void scanSoundDirectory();
    void scanMusicDirectory();
    void scanAllDirectories();

    void unload(const std::string& name);
    void unloadAll();
    void unloadByCategory(SoundCategory category);
    bool isLoaded(const std::string& name) const;

    // Flux alimente par le code. nullptr si l'AudioManager n'est pas initialise.
    std::shared_ptr<AudioStream> createStream(uint32_t sampleRate, uint32_t channels,
                                              SoundCategory category = SoundCategory::SFX);

    // =========================================================
    // LECTURE DE BASE
    // =========================================================
    void play(const std::string& name, float volume = 1.0f, bool loop = false);
    void playSFX(const std::string& name, float volume = 1.0f);
    void playMusic(const std::string& name, float volume = 0.7f, bool loop = true);
    void playOneShot(const std::string& filePath, float volume = 1.0f);
    void playRandom(const std::vector<std::string>& names, float volume = 1.0f);

    void stop(const std::string& name);
    void stopAll();
    void stopCategory(SoundCategory category);
    void pause(const std::string& name);
    void resume(const std::string& name);
    void pauseAll();
    void resumeAll();
    void stopMusic();
    void pauseMusic();
    void resumeMusic();

    // =========================================================
    // VOLUME ET FADES
    // =========================================================
    void setVolume(const std::string& name, float volume);
    void setMasterVolume(float volume);
    void setMusicVolume(float volume);
    void setSFXVolume(float volume);
    void setCategoryVolume(SoundCategory category, float volume);
    void fadeVolume(const std::string& name, float targetVolume, float duration);
    void fadeOutAndStop(const std::string& name, float duration);
    void fadeMasterVolume(float targetVolume, float duration);
    void fadeCategoryVolume(SoundCategory category, float targetVolume, float duration);
    void crossfadeMusic(const std::string& name, float fadeDuration = 1.0f, float targetVolume = -1.f);
    void fadeInMusic(const std::string& name, float duration = 1.0f, bool loop = true);
    void fadeOutMusic(float duration = 1.0f);

    float getMasterVolume() const;
    float getMusicVolume() const;
    float getSFXVolume() const;
    float getCategoryVolume(SoundCategory category) const;

    // =========================================================
    // CONTRÔLES AVANCÉS (PITCH, PAN, BOUCLE)
    // =========================================================
    void setPitch(const std::string& name, float pitch);
    void setPan(const std::string& name, float pan);
    void setLooping(const std::string& name, bool loop);

    // NOUVEAU : boucle sur une portion précise (en secondes)
    void setLoopPoints(const std::string& name, float startSeconds, float endSeconds);

    // NOUVEAU : pitch bend progressif
    void setPitchBend(const std::string& name, float targetPitch, float duration);

    // =========================================================
    // TEMPO (BPM) ET RYTHME
    // =========================================================
    void setBPM(float bpm);
    float getBPM() const { return m_bpm; }
    float getBeatTime() const;
    float getBarTime() const;
    int getCurrentBeat() const;
    int getCurrentBar() const;
    void resetTempoClock();
    void setTempoCallback(std::function<void(int beat, int bar)> callback);
    void playAtBeat(const std::string& name, int beatNumber, float volume = 1.0f, bool loop = false);
    void playAtBar(const std::string& name, int barNumber, float beatOffset = 0.f, float volume = 1.0f, bool loop = false);

    // =========================================================
    // EFFETS AUDIO (par son)
    // =========================================================
    void addEffect(const std::string& name, AudioEffectType type, float mix = 0.5f, float param1 = 0.f, float param2 = 0.f, float param3 = 0.f);
    void removeEffect(const std::string& name);
    void clearEffects(const std::string& name);
    void setEffectPreset(const std::string& name, AudioEffectType preset, float mix = 0.5f);

    // =========================================================
    // VISUALISATION GRAPHIQUE (MUSIQUES & SONS)
    // =========================================================
    // =========================================================
    static constexpr size_t VIS_BUFFER_FRAMES = 2048;
    std::vector<float> getWaveform(int sampleCount = 128) const;
    std::vector<float> getSpectrumBands(int bandCount = 32) const;
    float getPeakLevel() const;
    float getRMSLevel() const;
    void renderVisualizer(sf::RenderTarget& target,
                          const sf::FloatRect& bounds,
                          int bandCount = 32,
                          const sf::Color& barColor = sf::Color(0, 220, 255),
                          bool drawWaveform = true) const;

    // =========================================================
    // INFORMATION SUR LES SONS
    // =========================================================
    bool isPlaying(const std::string& name) const;
    bool isPaused(const std::string& name) const;
    float getSoundVolume(const std::string& name) const;
    float getSoundDuration(const std::string& name) const;
    float getSoundPosition(const std::string& name) const;
    void setSoundPosition(const std::string& name, float seconds);
    std::optional<SoundInfo> getSoundInfo(const std::string& name) const;
    std::vector<SoundInfo> getAllSoundInfos() const;
    std::vector<std::string> getLoadedNames() const;
    std::vector<std::string> getLoadedNamesByCategory(SoundCategory cat) const;
    std::string getCurrentMusic() const;
    int getActiveSoundCount() const;

    // =========================================================
    // SON 3D
    // =========================================================
    void setListenerPosition(float x, float y, float z);
    void setListenerDirection(float x, float y, float z);
    void setListenerVelocity(float x, float y, float z);
    void setListenerOrientation(float forwardX, float forwardY, float forwardZ,
                                float upX, float upY, float upZ);
    void setSound3DParams(const std::string& name, const Sound3DParams& params);
    void setSoundPosition3D(const std::string& name, float x, float y, float z);
    void setSoundVelocity3D(const std::string& name, float x, float y, float z);

    // =========================================================
    // ENREGISTREMENT
    // =========================================================
    bool startRecording(const std::string& fileName = "recording.wav",
                        std::function<void(const std::string&)> onComplete = nullptr,
                        std::function<void(float)> onProgress = nullptr);
    void stopRecording();
    bool isRecording() const;
    bool saveRecording(const std::string& filePath);
    void playRecording();
    void stopRecordingPlayback();
    bool isRecordingPlaying() const;
    std::vector<float> getRecordedSamples() const;
    float getRecordingDuration() const;

    // =========================================================
    // UTILITAIRES
    // =========================================================
    void printStatus() const;
    void playBeep(float frequency = 440.0f, float duration = 0.5f, float volume = 0.5f);
    void playClick();
    void playNotification();

    // =========================================================
    // CALLBACKS
    // =========================================================
    void setOnComplete(const std::string& name, std::function<void()> callback);
    void setOnAllSoundsStopped(std::function<void()> callback);
    void setOnMusicChanged(std::function<void(const std::string&)> callback);

    // =========================================================
    // RACCOURCIS
    // =========================================================
    void Play(const std::string& name) { playSFX(name); }
    void PlayMusic(const std::string& name) { playMusic(name); }
    void Stop(const std::string& name) { stop(name); }
    void StopAll() { stopAll(); }
    void SetVolume(float volume) { setMasterVolume(volume); }
    void Pause() { pauseMusic(); }
    void Resume() { resumeMusic(); }

private:
    // =========================================================
    // STRUCTURES INTERNES
    // =========================================================
    struct SoundData {
        ma_sound* sound = nullptr;
        std::string filePath;
        SoundCategory category = SoundCategory::SFX;
        bool loop = false;
        std::function<void()> onComplete;
        float volume = 1.0f;
        float pitch = 1.0f;
        float pan = 0.0f;
        bool isPaused = false;
        bool is3D = false;
        float fadeTarget = -1.f;
        float fadeSpeed = 0.f;
        Sound3DParams params3D;
        void* oggRes = nullptr;

        // Boucle points (en secondes)
        bool hasLoopPoints = false;
        float loopStartSeconds = 0.f;
        float loopEndSeconds = 0.f;

        // Pitch bend
        float pitchTarget = 1.0f;
        float pitchSpeed = 0.f;
        bool pitchBending = false;

        // Effets (simplifiés)
        void* effectNode = nullptr;
        AudioEffectType activeEffect = AudioEffectType::None;
        float effectMix = 0.5f;
    };

    struct FadeInfo {
        std::string name;
        float targetVolume = 0.f;
        float duration = 0.f;
        float elapsed = 0.f;
        bool isMaster = false;
        bool isCategory = false;
        bool stopOnEnd = false;
        SoundCategory category = SoundCategory::Master;
    };

    struct CrossfadeInfo {
        bool active = false;
        std::string fromName;
        std::string toName;
        float duration = 0.f;
        float elapsed = 0.f;
        float fromVolStart = 0.f;
        float toVolTarget = 0.f;
    };

    // =========================================================
    // MÉTHODES PRIVÉES
    // =========================================================
    void updateVolumeForCategory(SoundCategory category);
    bool createSound(const std::string& name, const std::string& filePath, SoundCategory category, bool stream);
    void updateFades(float dt);
    void updateCrossfade(float dt);
    void updateCompletionCallbacks();
    void updatePitchBends(float dt);
    void updateTempo(float dt);
    void updateEffects();
    std::string findFile(const std::string& directory, const std::string& name) const;
    void autoInitialize();
    void freeSoundData(SoundData* sd);
    void generateSineWave(float* buffer, int sampleCount, float frequency, float sampleRate);
    void applyEffect(SoundData& sd, AudioEffectType type, float mix, float p1, float p2, float p3);
    void destroyEffectNode(SoundData& sd);
    void attachSoundToGraph(SoundData& sd);
    void initVisualizerNode();
    void shutdownVisualizerNode();

    // =========================================================
    // MEMBRES
    // =========================================================
    ma_engine* m_engine = nullptr;
    void* m_categoryGroups[static_cast<int>(SoundCategory::Count)] = {};

    std::unordered_map<std::string, std::unique_ptr<SoundData>> m_sounds;
    std::unordered_map<SoundCategory, std::vector<std::string>> m_soundsByCategory;
    std::vector<std::weak_ptr<AudioStream>> m_streams;

    std::atomic<bool> m_initialized{false};
    AudioConfig m_config;
    float m_categoryVolumes[static_cast<int>(SoundCategory::Count)];

    mutable std::mutex m_mutex;
    std::mutex m_loadMutex;

    std::string m_currentMusic;
    std::vector<FadeInfo> m_fades;
    CrossfadeInfo m_crossfade;
    float m_masterFadeTarget = -1.f;
    float m_masterFadeSpeed = 0.f;

    // Tempo / rythme
    float m_bpm = 120.f;
    float m_tempoAccumulator = 0.f;
    int m_currentBeat = 0;
    int m_currentBar = 0;
    float m_beatDuration = 0.5f;
    std::function<void(int beat, int bar)> m_tempoCallback;
    bool m_tempoActive = false;

    // Enregistrement
    ma_device* m_recordDevice = nullptr;
    ma_decoder* m_recordDecoder = nullptr;
    ma_sound* m_recordSound = nullptr;
    RecordingData m_recording;
    std::unique_ptr<std::thread> m_recordThread;
    std::atomic<bool> m_recordThreadRunning{false};

    // Callbacks
    std::function<void()> m_onAllSoundsStopped;
    std::function<void(const std::string&)> m_onMusicChanged;

    std::chrono::steady_clock::time_point m_lastUpdateTime;
    bool m_firstUpdate = true;

    std::random_device m_rd;
    std::mt19937 m_rng;

    // Visualiseur temps réel (toutes musiques + sons)
    void* m_visualizerNode = nullptr;
    std::array<float, VIS_BUFFER_FRAMES> m_visMonoRing{};
    size_t m_visWritePos = 0;
    mutable std::mutex m_visMutex;
    mutable std::vector<float> m_visSmoothBands;
};

} // namespace win