// win/Audio/VoiceSystem.hpp
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

namespace win {

class AudioManager;

// =========================================================
// MODES DE SYNTHESE VOCALE
// =========================================================
enum class VoiceMode {
    Bleep,      // Synthese interne legere (voyelles / syllabes, 0 dependance externe)
    Synthetic,  // eSpeak NG si WINENGINE_WITH_ESPEAK est defini (sinon repli Bleep)
    Natural     // Piper via Sherpa-ONNX C API si WINENGINE_WITH_PIPER est defini (sinon repli)
};

// =========================================================
// EFFETS AUDIO PCM (appliques aux deux backends)
// =========================================================
struct VoiceEffects {
    float pitch = 1.0f;           // 0.5 = tres grave, 1.0 = normal, 1.5 = aigu
    float speed = 1.0f;           // Facteur de vitesse de parole (0.5 .. 2.0)

    bool enableRobot = false;     // Modulation en anneau (effet robot / Vocaloid)
    float robotFreqHz = 55.0f;

    bool enableVibrato = false;   // Leger tremblement de hauteur (style Vocaloid)
    float vibratoFreqHz = 6.0f;
    float vibratoDepth = 0.015f;

    bool enableEcho = false;      // Petit echo / reverb simple
    float echoDelaySec = 0.14f;
    float echoDecay = 0.35f;

    bool enableBitcrush = false;  // Grain retro / numerique
    int bitcrushSteps = 12;       // Nombre de paliers (plus bas = plus retro)

    float gain = 1.0f;            // Volume applique aux echantillons PCM
};

// =========================================================
// PROFIL DE VOIX PAR PERSONNAGE
// =========================================================
struct VoiceProfile {
    std::string name = "Default";
    VoiceMode mode = VoiceMode::Bleep;
    std::string language = "fr";

    // Parametres eSpeak NG (mode Synthetic)
    std::string espeakVoice = "fr";  // ex. "fr", "fr+f1", "fr+m3", "fr+whisper"
    int espeakPitch = 50;            // 0 .. 99
    int espeakRange = 65;            // 0 .. 99 (intonation / expressivite)
    int espeakRate = 175;            // Mots par minute

    // Parametres Piper / Sherpa-ONNX (mode Natural)
    int piperSpeakerId = 0;
    float piperLengthScale = 1.0f;   // 1.0 = normal, > 1.0 = plus lent

    // Parametres Bleep (mode sans dependance)
    float bleepBaseFreqHz = 240.0f;
    float bleepCharDuration = 0.055f;

    // Sortie SFML (0 .. 100)
    float volume = 85.0f;

    VoiceEffects effects;

    // Presets prets a l'emploi
    static VoiceProfile makeNaturalFR(float volume = 90.0f);
    static VoiceProfile makeVocaloid(float pitch = 1.28f, float volume = 85.0f);
    static VoiceProfile makeRobot(float volume = 85.0f);
    static VoiceProfile makeCuteBleep(float baseFreqHz = 320.0f, float volume = 75.0f);
};

// =========================================================
// CONFIGURATION PIPER / SHERPA-ONNX (OPTIONNEL)
// =========================================================
struct PiperConfig {
    std::string modelPath;      // ex. "assets/voices/vits-piper-fr_FR-siwis-medium/fr_FR-siwis-medium.onnx"
    std::string tokensPath;     // ex. "assets/voices/vits-piper-fr_FR-siwis-medium/tokens.txt"
    std::string dataDir;        // ex. "assets/voices/vits-piper-fr_FR-siwis-medium/espeak-ng-data"
    std::string voicesPath;     // Optionnel : si renseigne (ex. "voices.bin"), active le mode Kokoro (multilingue)
    std::string lexiconPath;    // Optionnel : lexicon.txt (VITS japonais/chinois) ou liste separee par virgules (Kokoro)
    std::string lang;           // Optionnel : ex. "ja", "en-us", "zh" (pour Kokoro >= v1.0 / Supertonic 3)
    std::string supertonicDir;  // Optionnel : dossier Supertonic 3 (contenant les 7 fichiers model/json/bin)
    int supertonicNumSteps = 8; // Etapes flow-matching Supertonic 3 (1..32, defaut 8)
    int numThreads = 2;
};

// =========================================================
// NOTE DE CHANT / CRI EXPRESSIF (PORTAMENTO + VIBRATO + ADSR)
// =========================================================
struct SustainNote {
    char vowel = 'A';           // 'A', 'E', 'I', 'O', 'U'
    float freqHz = 261.63f;     // Frequence cible en Hz (ex. 261.63 = Do4, 440 = La4)
    float durationSec = 0.4f;   // Duree de la note en secondes
    float vibratoDepth = 0.012f;// Intensite du vibrato (0.0 = fixe, 0.012 = vocal naturel)
    float vibratoFreqHz = 5.5f; // Vitesse du vibrato en Hz
    float glideSec = 0.06f;     // Duree du glissando (portamento) depuis la note precedente
};

// =========================================================
// BUFFER AUDIO GENERE (SORTIE PCM MONO 16 BITS)
// =========================================================
struct VoiceUtterance {
    std::vector<std::int16_t> samples;
    unsigned int sampleRate = 22050;
    VoiceProfile profile;

    bool valid() const { return !samples.empty() && sampleRate > 0; }
    float durationSec() const {
        return sampleRate > 0 ? static_cast<float>(samples.size()) / static_cast<float>(sampleRate) : 0.0f;
    }
};

// =========================================================
// VOICE SYSTEM (GENERATION ASYNCHRONE + LIP-SYNC + SFML 3)
// =========================================================
class VoiceSystem {
public:
    VoiceSystem();
    ~VoiceSystem();

    VoiceSystem(const VoiceSystem&) = delete;
    VoiceSystem& operator=(const VoiceSystem&) = delete;

    // Initialise le thread de synthese et, si compiles, eSpeak NG et/ou Piper.
    bool initialize(const PiperConfig& piperCfg = {});
    void shutdown();

    // Permet de savoir quels backends externes ont ete compiles.
    static bool isEspeakCompiled();
    static bool isPiperCompiled();

    // Envoie une phrase a synthetiser en arriere-plan (ne bloque jamais le rendu).
    // interrupt = true : vide la file d'attente et coupe la phrase en cours.
    void speak(const std::string& text, const VoiceProfile& profile, bool interrupt = false);

    // Maintient une voyelle ('A', 'E', 'I', 'O', 'U') ou un cri a une frequence precise (en Hz)
    // pendant durationSec secondes (ex. 2.0f), avec vibrato / robot / echo / lip-sync.
    void speakSustain(char vowel,
                      float freqHz,
                      float durationSec,
                      const VoiceProfile& profile,
                      bool interrupt = true);

    // Chante une suite continue de notes (glissando/portamento + vibrato progressif + ADSR)
    // sans coupure entre les voyelles (style Vocaloid leger, 0 dependance externe).
    void speakMelody(const std::vector<SustainNote>& notes,
                     const VoiceProfile& profile,
                     bool interrupt = true);

    // Coupe la lecture en cours et vide la file.
    void stop();

    // A appeler une fois par frame dans la boucle principale.
    // Lance les buffers prets dans SFML 3 et calcule le niveau de lip-sync.
    void update(float dt);

    // Etat courant
    bool isInitialized() const { return m_initialized; }
    bool hasAudioDevice() const { return m_audioAvailable; }
    bool isSpeaking() const;
    bool isSynthesizing() const { return m_synthesizing.load(); }
    std::size_t getPendingCount() const;

    // Niveau d'ouverture de la bouche entre 0.0 (silence) et 1.0 (voix forte).
    float getMouthOpenLevel() const { return m_mouthOpen; }

    // Optionnel : partager le AudioManager du jeu (un seul moteur miniaudio).
    // Si non appele, VoiceSystem cree son propre AudioManager interne.
    void setAudioManager(AudioManager* audioManager) { m_externalAudio = audioManager; }

    // Taille max de la file de phrases en attente.
    void setMaxQueueSize(std::size_t maxSize) { m_maxQueueSize = maxSize; }

    // Sauvegarde la derniere phrase generee en .wav (pratique pour debug ou pre-rendu).
    bool saveLastToWav(const std::string& filePath) const;

    // Callback optionnel appele sur le thread principal quand une phrase finit d'etre lue.
    void setOnFinished(std::function<void()> callback) { m_onFinished = std::move(callback); }

private:
    struct Job {
        std::string text;
        VoiceProfile profile;
        std::uint64_t generation = 0;
        bool isSustain = false;
        bool isMelody = false;
        char sustainVowel = 'A';
        float sustainFreqHz = 261.63f;
        float sustainDurationSec = 1.5f;
        std::vector<SustainNote> melodyNotes;
    };

    void workerLoop();
    VoiceUtterance synthesize(const std::string& text, const VoiceProfile& profile);
    VoiceUtterance synthesizeBleep(const std::string& text, const VoiceProfile& profile);
    VoiceUtterance synthesizeEspeak(const std::string& text, const VoiceProfile& profile);
    VoiceUtterance synthesizePiper(const std::string& text, const VoiceProfile& profile);
    VoiceUtterance synthesizeSustain(char vowel, float freqHz, float durationSec, const VoiceProfile& profile);
    VoiceUtterance synthesizeMelody(const std::vector<SustainNote>& notes, const VoiceProfile& profile);

    static void applyEffects(std::vector<std::int16_t>& samples,
                             unsigned int sampleRate,
                             const VoiceEffects& fx);
    void startPlayback(VoiceUtterance&& utterance);
    void updateLipSync(float dt);

    // Etat general
    bool m_initialized = false;
    bool m_espeakReady = false;
    bool m_piperReady = false;
    bool m_isSupertonic = false;
    std::string m_supertonicLang;
    int m_supertonicNumSteps = 8;
    void* m_piperHandle = nullptr;  // SherpaOnnxOfflineTts* (opaque pour eviter l'include dans le header)

    // Thread de synthese
    std::thread m_worker;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_synthesizing{false};
    std::atomic<std::uint64_t> m_generation{0};
    std::size_t m_maxQueueSize = 16;

    mutable std::mutex m_jobMutex;
    std::condition_variable m_jobCv;
    std::queue<Job> m_jobs;

    mutable std::mutex m_readyMutex;
    std::queue<std::pair<std::uint64_t, VoiceUtterance>> m_ready;

    AudioManager* activeAudio() const;

    // Lecture via win::AudioManager / miniaudio (thread principal uniquement)
    AudioManager* m_externalAudio = nullptr;
    std::unique_ptr<AudioManager> m_ownedAudio;
    bool m_audioAvailable = false;
    bool m_silentPlaying = false;
    float m_silentElapsedSec = 0.0f;
    std::vector<float> m_floatSamples;  // reste vivant tant que miniaudio lit le son
    VoiceUtterance m_currentUtterance;
    bool m_wasPlaying = false;

    // Lip-sync
    float m_mouthOpen = 0.0f;

    // Callback
    std::function<void()> m_onFinished;
};

} // namespace win