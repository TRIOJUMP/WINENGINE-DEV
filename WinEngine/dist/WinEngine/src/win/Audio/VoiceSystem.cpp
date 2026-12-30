// win/Audio/VoiceSystem.cpp
#include <win/Audio/VoiceSystem.hpp>
#include <win/Audio/AudioManager.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>

#ifdef WINENGINE_WITH_ESPEAK
    #include <espeak-ng/speak_lib.h>
#endif

#ifdef WINENGINE_WITH_PIPER
    #include <sherpa-onnx/c-api/c-api.h>
#endif

namespace win {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kOutputSampleRate = 48000;
constexpr const char* kVoiceSoundName = "__win_voice_current__";

inline std::int16_t clampInt16(float value) {
    if (value > 32767.0f) return 32767;
    if (value < -32768.0f) return -32768;
    return static_cast<std::int16_t>(value);
}

#ifdef WINENGINE_WITH_ESPEAK
std::vector<std::int16_t>* g_espeakCapture = nullptr;

int espeakCallback(short* wav, int numSamples, espeak_EVENT* /*events*/) {
    if (wav && numSamples > 0 && g_espeakCapture) {
        g_espeakCapture->insert(g_espeakCapture->end(), wav, wav + numSamples);
    }
    return 0; // 0 = continuer la synthese
}
#endif

bool writeWavFile(const std::string& path,
                  const std::vector<std::int16_t>& samples,
                  unsigned int sampleRate) {
    std::ofstream file(path, std::ios::binary);
    if (!file.is_open()) return false;

    const std::uint32_t dataSize = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
    const std::uint32_t chunkSize = 36 + dataSize;
    const std::uint16_t audioFormat = 1; // PCM
    const std::uint16_t numChannels = 1;
    const std::uint16_t bitsPerSample = 16;
    const std::uint32_t byteRate = sampleRate * numChannels * (bitsPerSample / 8);
    const std::uint16_t blockAlign = numChannels * (bitsPerSample / 8);
    const std::uint32_t subchunk1Size = 16;

    file.write("RIFF", 4);
    file.write(reinterpret_cast<const char*>(&chunkSize), 4);
    file.write("WAVE", 4);
    file.write("fmt ", 4);
    file.write(reinterpret_cast<const char*>(&subchunk1Size), 4);
    file.write(reinterpret_cast<const char*>(&audioFormat), 2);
    file.write(reinterpret_cast<const char*>(&numChannels), 2);
    file.write(reinterpret_cast<const char*>(&sampleRate), 4);
    file.write(reinterpret_cast<const char*>(&byteRate), 4);
    file.write(reinterpret_cast<const char*>(&blockAlign), 2);
    file.write(reinterpret_cast<const char*>(&bitsPerSample), 2);
    file.write("data", 4);
    file.write(reinterpret_cast<const char*>(&dataSize), 4);
    if (dataSize > 0) {
        file.write(reinterpret_cast<const char*>(samples.data()), dataSize);
    }
    return file.good();
}

} // namespace

// =========================================================
// PRESETS DE PROFILS
// =========================================================

VoiceProfile VoiceProfile::makeNaturalFR(float volume) {
    VoiceProfile p;
    p.name = "NaturalFR";
    p.mode = VoiceMode::Natural;
    p.language = "fr";
    p.espeakVoice = "fr";
    p.volume = volume;
    return p;
}

VoiceProfile VoiceProfile::makeVocaloid(float pitch, float volume) {
    VoiceProfile p;
    p.name = "Vocaloid";
    p.mode = VoiceMode::Synthetic;
    p.language = "fr";
    p.espeakVoice = "fr+f2";
    p.espeakPitch = 68;
    p.espeakRange = 85;
    p.espeakRate = 190;
    p.bleepBaseFreqHz = 380.0f;
    p.volume = volume;
    p.effects.pitch = pitch;
    p.effects.enableVibrato = true;
    p.effects.vibratoFreqHz = 6.2f;
    p.effects.vibratoDepth = 0.018f;
    p.effects.enableEcho = true;
    p.effects.echoDelaySec = 0.09f;
    p.effects.echoDecay = 0.22f;
    return p;
}

VoiceProfile VoiceProfile::makeRobot(float volume) {
    VoiceProfile p;
    p.name = "Robot";
    p.mode = VoiceMode::Synthetic;
    p.language = "fr";
    p.espeakVoice = "fr+m3";
    p.espeakPitch = 38;
    p.espeakRange = 15;
    p.espeakRate = 165;
    p.bleepBaseFreqHz = 160.0f;
    p.volume = volume;
    p.effects.enableRobot = true;
    p.effects.robotFreqHz = 60.0f;
    p.effects.enableBitcrush = true;
    p.effects.bitcrushSteps = 10;
    return p;
}

VoiceProfile VoiceProfile::makeCuteBleep(float baseFreqHz, float volume) {
    VoiceProfile p;
    p.name = "CuteBleep";
    p.mode = VoiceMode::Bleep;
    p.bleepBaseFreqHz = baseFreqHz;
    p.bleepCharDuration = 0.052f;
    p.volume = volume;
    return p;
}

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR / INIT
// =========================================================

VoiceSystem::VoiceSystem() = default;

VoiceSystem::~VoiceSystem() {
    shutdown();
}

bool VoiceSystem::isEspeakCompiled() {
#ifdef WINENGINE_WITH_ESPEAK
    return true;
#else
    return false;
#endif
}

bool VoiceSystem::isPiperCompiled() {
#ifdef WINENGINE_WITH_PIPER
    return true;
#else
    return false;
#endif
}

bool VoiceSystem::initialize(const PiperConfig& piperCfg) {
    if (m_initialized) return true;

#ifdef WINENGINE_WITH_ESPEAK
    // eSpeak NG ne doit etre initialise qu'une seule fois par processus :
    // rappeler espeak_Initialize() apres espeak_Terminate() peut planter sous Windows.
    static bool s_espeakInitialized = false;
    if (s_espeakInitialized) {
        m_espeakReady = true;
    } else {
        // Cherche le dossier parent contenant "espeak-ng-data/phontab"
        // (evite le chemin MSYS2 "/ucrt64/share/espeak-ng-data" invalide sous Windows natif)
        namespace fs = std::filesystem;
        std::string espeakParent;
        std::vector<std::string> candidates;
        if (!piperCfg.dataDir.empty()) {
            fs::path dp(piperCfg.dataDir);
            if (fs::exists(dp / "phontab") && dp.has_parent_path()) {
                candidates.push_back(dp.parent_path().string());
            }
        }
        candidates.push_back("assets/voices");
        candidates.push_back("assets");
        candidates.push_back(".");
        candidates.push_back("C:/msys64/ucrt64/share");

        for (const auto& c : candidates) {
            if (fs::exists(fs::path(c) / "espeak-ng-data" / "phontab")) {
                espeakParent = c;
                break;
            }
        }

        if (!espeakParent.empty()) {
            int rate = espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 500, espeakParent.c_str(), 0);
            if (rate > 0) {
                espeak_SetSynthCallback(espeakCallback);
                s_espeakInitialized = true;
                m_espeakReady = true;
                std::cout << "[VoiceSystem] eSpeak NG pret (" << espeakParent << "/espeak-ng-data)." << std::endl;
            } else {
                std::cerr << "[VoiceSystem] Echec d'initialisation eSpeak NG (repli Bleep actif)." << std::endl;
            }
        } else {
            std::cerr << "[VoiceSystem] Dossier espeak-ng-data introuvable (repli Bleep actif)." << std::endl;
        }
    }
#endif

#ifdef WINENGINE_WITH_PIPER
    m_isSupertonic = false;
    m_supertonicLang.clear();
    m_supertonicNumSteps = 8;
    if (!piperCfg.supertonicDir.empty()) {
        namespace fs = std::filesystem;
        const fs::path dir(piperCfg.supertonicDir);
        const fs::path dp   = dir / "duration_predictor.int8.onnx";
        const fs::path te   = dir / "text_encoder.int8.onnx";
        const fs::path ve   = dir / "vector_estimator.int8.onnx";
        const fs::path voc  = dir / "vocoder.int8.onnx";
        const fs::path tjs  = dir / "tts.json";
        const fs::path uni  = dir / "unicode_indexer.bin";
        const fs::path vsty = dir / "voice.bin";

        bool filesOk = true;
        for (const auto& p : {dp, te, ve, voc, tjs, uni, vsty}) {
            if (!fs::exists(p)) {
                std::cerr << "[VoiceSystem] Fichier Supertonic introuvable : " << p << std::endl;
                filesOk = false;
            }
        }

        if (filesOk) {
            const std::string dpS   = dp.string();
            const std::string teS   = te.string();
            const std::string veS   = ve.string();
            const std::string vocS  = voc.string();
            const std::string tjsS  = tjs.string();
            const std::string uniS  = uni.string();
            const std::string vstyS = vsty.string();

            SherpaOnnxOfflineTtsConfig config{};
            config.model.supertonic.duration_predictor = dpS.c_str();
            config.model.supertonic.text_encoder       = teS.c_str();
            config.model.supertonic.vector_estimator   = veS.c_str();
            config.model.supertonic.vocoder            = vocS.c_str();
            config.model.supertonic.tts_json           = tjsS.c_str();
            config.model.supertonic.unicode_indexer    = uniS.c_str();
            config.model.supertonic.voice_style        = vstyS.c_str();
            config.model.num_threads = std::max(1, piperCfg.numThreads);
            config.model.provider = "cpu";
            config.max_num_sentences = 1;

            const SherpaOnnxOfflineTts* tts = SherpaOnnxCreateOfflineTts(&config);
            if (tts) {
                m_piperHandle = const_cast<SherpaOnnxOfflineTts*>(tts);
                m_piperReady = true;
                m_isSupertonic = true;
                m_supertonicLang = piperCfg.lang.empty() ? "ja" : piperCfg.lang;
                m_supertonicNumSteps = std::clamp(piperCfg.supertonicNumSteps, 1, 32);
                std::cout << "[VoiceSystem] Supertonic 3 pret : lang=" << m_supertonicLang
                          << " speakers=" << SherpaOnnxOfflineTtsNumSpeakers(tts)
                          << " rate=" << SherpaOnnxOfflineTtsSampleRate(tts) << " Hz" << std::endl;
            } else {
                std::cerr << "[VoiceSystem] Echec de chargement Supertonic 3 : "
                          << piperCfg.supertonicDir << std::endl;
            }
        }
    } else if (!piperCfg.modelPath.empty() && !piperCfg.tokensPath.empty()) {
        namespace fs = std::filesystem;
        bool filesOk = true;
        if (!fs::exists(piperCfg.modelPath)) {
            std::cerr << "[VoiceSystem] Modele introuvable : " << piperCfg.modelPath << std::endl;
            filesOk = false;
        }
        if (!fs::exists(piperCfg.tokensPath)) {
            std::cerr << "[VoiceSystem] Fichier tokens introuvable : " << piperCfg.tokensPath << std::endl;
            filesOk = false;
        }
        if (!piperCfg.voicesPath.empty() && !fs::exists(piperCfg.voicesPath)) {
            std::cerr << "[VoiceSystem] Fichier voices.bin Kokoro introuvable : " << piperCfg.voicesPath << std::endl;
            filesOk = false;
        }
        if (!piperCfg.dataDir.empty() && !fs::exists(piperCfg.dataDir)) {
            std::cerr << "[VoiceSystem] Dossier dataDir introuvable : " << piperCfg.dataDir << std::endl;
            filesOk = false;
        }

        if (filesOk) {
            SherpaOnnxOfflineTtsConfig config{};
            std::string autoLexicons = piperCfg.lexiconPath;
            const bool useAutoLexicon = autoLexicons.empty() && (
                piperCfg.voicesPath.empty() || piperCfg.lang.empty() ||
                piperCfg.lang == "en" || piperCfg.lang == "en-us" || piperCfg.lang == "en-gb" || piperCfg.lang == "zh");
            if (useAutoLexicon) {
                fs::path modelDir = fs::path(piperCfg.modelPath).parent_path();
                if (fs::exists(modelDir) && fs::is_directory(modelDir)) {
                    for (const auto& entry : fs::directory_iterator(modelDir)) {
                        if (!entry.is_regular_file()) continue;
                        std::string fname = entry.path().filename().string();
                        if (fname.rfind("lexicon", 0) == 0 && entry.path().extension() == ".txt") {
                            if (!autoLexicons.empty()) autoLexicons += ",";
                            autoLexicons += entry.path().string();
                        }
                    }
                }
            }

            if (!piperCfg.voicesPath.empty()) {
                // Mode Kokoro >= v1.0 (multi-lang) : Sherpa-ONNX exige lexicon ou lang,
                // sinon InitFrontend appelle exit(-1).
                config.model.kokoro.model = piperCfg.modelPath.c_str();
                config.model.kokoro.voices = piperCfg.voicesPath.c_str();
                config.model.kokoro.tokens = piperCfg.tokensPath.c_str();
                config.model.kokoro.data_dir = piperCfg.dataDir.empty() ? nullptr : piperCfg.dataDir.c_str();
                if (!autoLexicons.empty()) {
                    config.model.kokoro.lexicon = autoLexicons.c_str();
                }
                if (!piperCfg.lang.empty()) {
                    config.model.kokoro.lang = piperCfg.lang.c_str();
                } else if (autoLexicons.empty()) {
                    config.model.kokoro.lang = "en-us";
                }
                std::cout << "[VoiceSystem] Kokoro config : lang="
                          << (config.model.kokoro.lang ? config.model.kokoro.lang : "(vide)")
                          << " lexicon="
                          << (config.model.kokoro.lexicon ? config.model.kokoro.lexicon : "(aucun)")
                          << " dataDir="
                          << (config.model.kokoro.data_dir ? config.model.kokoro.data_dir : "(aucun)")
                          << std::endl;
            } else {
                // Mode Piper / VITS (FR, EN, ou VITS japonais avec lexicon.txt)
                config.model.vits.model = piperCfg.modelPath.c_str();
                config.model.vits.tokens = piperCfg.tokensPath.c_str();
                config.model.vits.data_dir = piperCfg.dataDir.empty() ? nullptr : piperCfg.dataDir.c_str();
                if (!autoLexicons.empty() && autoLexicons.find(',') == std::string::npos) {
                    config.model.vits.lexicon = autoLexicons.c_str();
                    std::cout << "[VoiceSystem] VITS lexicon : " << autoLexicons << std::endl;
                }
                config.model.vits.noise_scale = 0.667f;
                config.model.vits.noise_scale_w = 0.8f;
                config.model.vits.length_scale = 1.0f;
            }
            config.model.num_threads = std::max(1, piperCfg.numThreads);
            config.model.provider = "cpu";
            config.max_num_sentences = 1;

            const SherpaOnnxOfflineTts* tts = SherpaOnnxCreateOfflineTts(&config);
            if (tts) {
                m_piperHandle = const_cast<SherpaOnnxOfflineTts*>(tts);
                m_piperReady = true;
                std::cout << "[VoiceSystem] Sherpa-ONNX pret : "
                          << SherpaOnnxOfflineTtsNumSpeakers(tts) << " locuteur(s), "
                          << SherpaOnnxOfflineTtsSampleRate(tts) << " Hz" << std::endl;
            } else {
                std::cerr << "[VoiceSystem] Echec de chargement du modele Sherpa-ONNX : "
                          << piperCfg.modelPath << std::endl;
            }
        }
    }
#else
    (void)piperCfg;
#endif

    // Utilise le AudioManager partage s'il est fourni, sinon en cree un interne (miniaudio)
    if (m_externalAudio) {
        m_audioAvailable = m_externalAudio->isInitialized();
    } else {
        m_ownedAudio = std::make_unique<AudioManager>();
        AudioConfig cfg;
        cfg.sampleRate = kOutputSampleRate;
        cfg.channels = 2;
        m_audioAvailable = m_ownedAudio->initialize(cfg);
    }

    if (!m_audioAvailable) {
        std::cerr << "[VoiceSystem] AudioManager indisponible : "
                  << "mode muet actif (lip-sync + export WAV OK)." << std::endl;
    } else {
        std::cout << "[VoiceSystem] Initialise via win::AudioManager (miniaudio)." << std::endl;
    }

    m_running.store(true);
    m_worker = std::thread(&VoiceSystem::workerLoop, this);
    m_initialized = true;
    return true;
}

void VoiceSystem::shutdown() {
    if (!m_initialized) return;

    stop();

    m_running.store(false);
    m_jobCv.notify_all();
    if (m_worker.joinable()) {
        m_worker.join();
    }

#ifdef WINENGINE_WITH_PIPER
    if (m_piperHandle) {
        SherpaOnnxDestroyOfflineTts(static_cast<const SherpaOnnxOfflineTts*>(m_piperHandle));
        m_piperHandle = nullptr;
        m_piperReady = false;
        m_isSupertonic = false;
    }
#endif

#ifdef WINENGINE_WITH_ESPEAK
    // Ne pas appeler espeak_Terminate() ici : on garde eSpeak NG initialise
    // une seule fois pour toute la duree du processus afin d'eviter un crash
    // au changement de modele/langue (shutdown -> initialize).
    m_espeakReady = false;
#endif

    m_ownedAudio.reset();
    m_floatSamples.clear();
    m_audioAvailable = false;
    m_initialized = false;
}

// =========================================================
// API PUBLIQUE
// =========================================================

void VoiceSystem::speak(const std::string& text, const VoiceProfile& profile, bool interrupt) {
    if (!m_initialized || text.empty()) return;

    if (interrupt) {
        stop();
    }

    std::uint64_t gen = m_generation.load();
    {
        std::lock_guard<std::mutex> lock(m_jobMutex);
        if (m_jobs.size() >= m_maxQueueSize) {
            m_jobs.pop();
        }
        m_jobs.push(Job{text, profile, gen});
    }
    m_jobCv.notify_one();
}

void VoiceSystem::speakSustain(char vowel,
                               float freqHz,
                               float durationSec,
                               const VoiceProfile& profile,
                               bool interrupt) {
    if (!m_initialized) return;

    if (interrupt) {
        stop();
    }

    Job job;
    job.profile = profile;
    job.generation = m_generation.load();
    job.isSustain = true;
    job.sustainVowel = vowel;
    job.sustainFreqHz = std::clamp(freqHz, 65.0f, 1200.0f);
    job.sustainDurationSec = std::clamp(durationSec, 0.1f, 8.0f);

    {
        std::lock_guard<std::mutex> lock(m_jobMutex);
        if (m_jobs.size() >= m_maxQueueSize) {
            m_jobs.pop();
        }
        m_jobs.push(std::move(job));
    }
    m_jobCv.notify_one();
}

void VoiceSystem::speakMelody(const std::vector<SustainNote>& notes,
                              const VoiceProfile& profile,
                              bool interrupt) {
    if (!m_initialized || notes.empty()) return;

    if (interrupt) {
        stop();
    }

    Job job;
    job.profile = profile;
    job.generation = m_generation.load();
    job.isMelody = true;
    job.melodyNotes = notes;
    for (auto& n : job.melodyNotes) {
        n.freqHz = std::clamp(n.freqHz, 65.0f, 1200.0f);
        n.durationSec = std::clamp(n.durationSec, 0.05f, 8.0f);
        n.vibratoDepth = std::clamp(n.vibratoDepth, 0.0f, 0.08f);
        n.vibratoFreqHz = std::clamp(n.vibratoFreqHz, 0.5f, 12.0f);
        n.glideSec = std::clamp(n.glideSec, 0.0f, n.durationSec);
    }

    {
        std::lock_guard<std::mutex> lock(m_jobMutex);
        if (m_jobs.size() >= m_maxQueueSize) {
            m_jobs.pop();
        }
        m_jobs.push(std::move(job));
    }
    m_jobCv.notify_one();
}

void VoiceSystem::stop() {
    m_generation.fetch_add(1);

    {
        std::lock_guard<std::mutex> lock(m_jobMutex);
        std::queue<Job> empty;
        m_jobs.swap(empty);
    }
    {
        std::lock_guard<std::mutex> lock(m_readyMutex);
        std::queue<std::pair<std::uint64_t, VoiceUtterance>> empty;
        m_ready.swap(empty);
    }

    if (AudioManager* audio = activeAudio()) {
        if (audio->isInitialized()) {
            audio->stop(kVoiceSoundName);
        }
    }
    m_silentPlaying = false;
    m_silentElapsedSec = 0.0f;
    m_wasPlaying = false;
    m_mouthOpen = 0.0f;
}

void VoiceSystem::update(float dt) {
    if (!m_initialized) return;

    bool currentlyPlaying = false;
    if (AudioManager* audio = activeAudio()) {
        if (audio->isInitialized() && audio->isPlaying(kVoiceSoundName)) {
            currentlyPlaying = true;
        }
    }
    if (!currentlyPlaying && m_silentPlaying && m_currentUtterance.valid()) {
        m_silentElapsedSec += dt;
        if (m_silentElapsedSec < m_currentUtterance.durationSec()) {
            currentlyPlaying = true;
        } else {
            m_silentPlaying = false;
        }
    }

    if (m_wasPlaying && !currentlyPlaying) {
        m_wasPlaying = false;
        if (m_onFinished) {
            m_onFinished();
        }
    }

    if (!currentlyPlaying) {
        VoiceUtterance next;
        bool hasNext = false;
        const std::uint64_t currentGen = m_generation.load();

        {
            std::lock_guard<std::mutex> lock(m_readyMutex);
            while (!m_ready.empty()) {
                auto front = std::move(m_ready.front());
                m_ready.pop();
                if (front.first == currentGen && front.second.valid()) {
                    next = std::move(front.second);
                    hasNext = true;
                    break;
                }
            }
        }

        if (hasNext) {
            startPlayback(std::move(next));
        }
    }

    updateLipSync(dt);
}

AudioManager* VoiceSystem::activeAudio() const {
    return m_externalAudio ? m_externalAudio : m_ownedAudio.get();
}

bool VoiceSystem::isSpeaking() const {
    if (AudioManager* audio = activeAudio()) {
        if (audio->isInitialized() && audio->isPlaying(kVoiceSoundName)) {
            return true;
        }
    }
    return m_silentPlaying;
}

std::size_t VoiceSystem::getPendingCount() const {
    std::size_t count = 0;
    {
        std::lock_guard<std::mutex> lock(m_jobMutex);
        count += m_jobs.size();
    }
    {
        std::lock_guard<std::mutex> lock(m_readyMutex);
        count += m_ready.size();
    }
    return count;
}

bool VoiceSystem::saveLastToWav(const std::string& filePath) const {
    if (!m_currentUtterance.valid()) return false;
    return writeWavFile(filePath, m_currentUtterance.samples, m_currentUtterance.sampleRate);
}

// =========================================================
// THREAD DE SYNTHESE
// =========================================================

void VoiceSystem::workerLoop() {
    while (m_running.load()) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(m_jobMutex);
            m_jobCv.wait(lock, [&]() {
                return !m_running.load() || !m_jobs.empty();
            });
            if (!m_running.load() && m_jobs.empty()) break;
            if (m_jobs.empty()) continue;

            job = std::move(m_jobs.front());
            m_jobs.pop();
        }

        if (job.generation != m_generation.load()) {
            continue;
        }

        m_synthesizing.store(true);
        VoiceUtterance utt;
        if (job.isMelody) {
            utt = synthesizeMelody(job.melodyNotes, job.profile);
        } else if (job.isSustain) {
            utt = synthesizeSustain(job.sustainVowel, job.sustainFreqHz, job.sustainDurationSec, job.profile);
        } else {
            utt = synthesize(job.text, job.profile);
        }
        m_synthesizing.store(false);

        if (utt.valid() && job.generation == m_generation.load()) {
            std::lock_guard<std::mutex> lock(m_readyMutex);
            m_ready.push({job.generation, std::move(utt)});
        }
    }
}

VoiceUtterance VoiceSystem::synthesize(const std::string& text, const VoiceProfile& profile) {
    VoiceUtterance result;

    if (profile.mode == VoiceMode::Natural) {
        result = synthesizePiper(text, profile);
        if (!result.valid()) {
            result = synthesizeEspeak(text, profile);
        }
        if (!result.valid()) {
            result = synthesizeBleep(text, profile);
        }
    } else if (profile.mode == VoiceMode::Synthetic) {
        result = synthesizeEspeak(text, profile);
        if (!result.valid()) {
            result = synthesizeBleep(text, profile);
        }
    } else {
        result = synthesizeBleep(text, profile);
    }

    if (result.valid()) {
        result.profile = profile;
        applyEffects(result.samples, result.sampleRate, profile.effects);
    }
    return result;
}

// =========================================================
// BACKEND 1 : BLEEP / VOYELLES INTERNE (0 DEPENDANCE)
// =========================================================

VoiceUtterance VoiceSystem::synthesizeBleep(const std::string& text, const VoiceProfile& profile) {
    VoiceUtterance utt;
    utt.sampleRate = 22050;

    const float speed = std::clamp(profile.effects.speed, 0.4f, 2.5f);
    const float charDur = std::clamp(profile.bleepCharDuration / speed, 0.02f, 0.25f);
    const std::size_t samplesPerChar = static_cast<std::size_t>(charDur * utt.sampleRate);

    std::mt19937 rng(static_cast<unsigned int>(std::hash<std::string>{}(text)));
    std::uniform_real_distribution<float> jitter(-0.08f, 0.08f);

    double phase = 0.0;
    for (unsigned char uc : text) {
        char c = static_cast<char>(std::tolower(uc));
        if (c == ' ' || c == '\t' || c == '\n') {
            utt.samples.insert(utt.samples.end(), samplesPerChar / 2, 0);
            continue;
        }
        if (c == '.' || c == ',' || c == '!' || c == '?') {
            utt.samples.insert(utt.samples.end(), samplesPerChar, 0);
            continue;
        }

        // Petite variation selon la lettre pour simuler des syllabes
        float semitone = static_cast<float>((uc % 7) - 3) * 0.65f;
        float freq = profile.bleepBaseFreqHz * std::pow(2.0f, semitone / 12.0f);
        if (c == 'a' || c == 'o') freq *= 0.92f;
        else if (c == 'i' || c == 'e') freq *= 1.12f;
        else if (c == 'u') freq *= 0.85f;
        freq *= (1.0f + jitter(rng));

        for (std::size_t i = 0; i < samplesPerChar; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(samplesPerChar);
            // Enveloppe douce (evite les clics audio)
            float env = 1.0f;
            if (t < 0.15f) env = t / 0.15f;
            else if (t > 0.72f) env = (1.0f - t) / 0.28f;

            phase += (2.0 * kPi * freq) / static_cast<double>(utt.sampleRate);
            float wave = static_cast<float>(0.65 * std::sin(phase) + 0.25 * std::sin(2.0 * phase) + 0.10 * std::sin(3.0 * phase));
            utt.samples.push_back(clampInt16(wave * env * 14000.0f));
        }
    }

    return utt;
}

// =========================================================
// BACKEND 2 : ESPEAK NG (MODE SYNTHETIC / VOCALOID)
// =========================================================

VoiceUtterance VoiceSystem::synthesizeEspeak(const std::string& text, const VoiceProfile& profile) {
    VoiceUtterance utt;
#ifdef WINENGINE_WITH_ESPEAK
    if (!m_espeakReady) return utt;

    std::string voiceName = profile.espeakVoice.empty() ? profile.language : profile.espeakVoice;
    espeak_SetVoiceByName(voiceName.c_str());

    const int rate = std::clamp(static_cast<int>(profile.espeakRate * profile.effects.speed), 80, 450);
    espeak_SetParameter(espeakRATE, rate, 0);
    espeak_SetParameter(espeakPITCH, std::clamp(profile.espeakPitch, 0, 99), 0);
    espeak_SetParameter(espeakRANGE, std::clamp(profile.espeakRange, 0, 99), 0);

    utt.sampleRate = 22050;
    g_espeakCapture = &utt.samples;

    unsigned int flags = espeakCHARS_UTF8;
    espeak_Synth(text.c_str(),
                 text.size() + 1,
                 0,
                 POS_CHARACTER,
                 0,
                 flags,
                 nullptr,
                 nullptr);
    espeak_Synchronize();

    g_espeakCapture = nullptr;
#else
    (void)text;
    (void)profile;
#endif
    return utt;
}

// =========================================================
// BACKEND 3 : PIPER VIA SHERPA-ONNX C API (MODE NATURAL)
// =========================================================

VoiceUtterance VoiceSystem::synthesizePiper(const std::string& text, const VoiceProfile& profile) {
    VoiceUtterance utt;
#ifdef WINENGINE_WITH_PIPER
    if (!m_piperReady || !m_piperHandle) {
        std::cerr << "[VoiceSystem] Synthese Piper/Kokoro ignoree : modele non pret." << std::endl;
        return utt;
    }

    const float speed = std::clamp(profile.effects.speed, 0.4f, 2.5f);
    const SherpaOnnxOfflineTts* tts = static_cast<const SherpaOnnxOfflineTts*>(m_piperHandle);
    const int numSpeakers = SherpaOnnxOfflineTtsNumSpeakers(tts);
    const int sid = (numSpeakers > 0) ? std::clamp(profile.piperSpeakerId, 0, numSpeakers - 1) : 0;
    SherpaOnnxGenerationConfig genCfg{};
    genCfg.silence_scale = 0.2f;
    genCfg.speed = speed;
    genCfg.sid = sid;
    std::string extraJson;
    if (m_isSupertonic) {
        genCfg.num_steps = m_supertonicNumSteps;
        extraJson = std::string("{\"lang\":\"") + m_supertonicLang + "\"}";
        genCfg.extra = extraJson.c_str();
    }
    const SherpaOnnxGeneratedAudio* audio =
        SherpaOnnxOfflineTtsGenerateWithConfig(tts, text.c_str(), &genCfg, nullptr, nullptr);

    if (audio && audio->samples && audio->n > 0) {
        std::cout << "[VoiceSystem] Synthese OK : sid=" << sid
                  << " samples=" << audio->n
                  << " rate=" << audio->sample_rate << std::endl;
        utt.sampleRate = static_cast<unsigned int>(audio->sample_rate);
        utt.samples.reserve(static_cast<std::size_t>(audio->n));
        for (int32_t i = 0; i < audio->n; ++i) {
            utt.samples.push_back(clampInt16(audio->samples[i] * 32767.0f));
        }
    } else {
        std::cerr << "[VoiceSystem] Synthese VIDE : sid=" << sid
                  << " numSpeakers=" << numSpeakers
                  << " speed=" << speed
                  << " n=" << (audio ? audio->n : -1)
                  << " text='" << text << "'" << std::endl;
    }
    if (audio) {
        SherpaOnnxDestroyOfflineTtsGeneratedAudio(audio);
    }
#else
    (void)text;
    (void)profile;
#endif
    return utt;
}

// =========================================================
// BACKEND 4 : SUSTAIN / NOTE TENUE / CRI (FORMANTS A E I O U)
// =========================================================

VoiceUtterance VoiceSystem::synthesizeSustain(char vowel,
                                              float freqHz,
                                              float durationSec,
                                              const VoiceProfile& profile) {
    SustainNote note;
    note.vowel = vowel;
    note.freqHz = freqHz;
    note.durationSec = durationSec;
    note.vibratoDepth = 0.012f;
    note.vibratoFreqHz = 5.5f;
    note.glideSec = 0.0f;
    return synthesizeMelody({note}, profile);
}

VoiceUtterance VoiceSystem::synthesizeMelody(const std::vector<SustainNote>& notes,
                                             const VoiceProfile& profile) {
    VoiceUtterance utt;
    utt.sampleRate = 22050;
    utt.profile = profile;
    if (notes.empty()) return utt;

    const float sr = static_cast<float>(utt.sampleRate);
    double totalDur = 0.0;
    for (const auto& n : notes) totalDur += static_cast<double>(n.durationSec);
    const std::size_t totalSamples = static_cast<std::size_t>(totalDur * static_cast<double>(utt.sampleRate));
    if (totalSamples == 0) return utt;
    utt.samples.reserve(totalSamples);

    auto vowelFormants = [](char vowel, float& f1, float& f2, float& f3) {
        const char v = static_cast<char>(std::toupper(static_cast<unsigned char>(vowel)));
        f1 = 730.0f; f2 = 1090.0f; f3 = 2440.0f; // A
        if (v == 'E') { f1 = 530.0f; f2 = 1840.0f; f3 = 2480.0f; }
        else if (v == 'I') { f1 = 270.0f; f2 = 2290.0f; f3 = 3010.0f; }
        else if (v == 'O') { f1 = 570.0f; f2 = 840.0f;  f3 = 2410.0f; }
        else if (v == 'U') { f1 = 300.0f; f2 = 870.0f;  f3 = 2240.0f; }
    };

    struct Resonator {
        float b0 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float y1 = 0.0f, y2 = 0.0f;
        void setup(float centerHz, float bandwidthHz, float sampleRate) {
            float r = std::exp(-static_cast<float>(kPi) * bandwidthHz / sampleRate);
            float theta = 2.0f * static_cast<float>(kPi) * centerHz / sampleRate;
            a1 = -2.0f * r * std::cos(theta);
            a2 = r * r;
            b0 = 1.0f - r;
        }
        float process(float x) {
            float y = b0 * x - a1 * y1 - a2 * y2;
            y2 = y1;
            y1 = y;
            return y;
        }
    };

    Resonator r1, r2, r3;
    float curF1 = 730.0f, curF2 = 1090.0f, curF3 = 2440.0f;
    vowelFormants(notes[0].vowel, curF1, curF2, curF3);
    r1.setup(curF1, 75.0f, sr);
    r2.setup(curF2, 100.0f, sr);
    r3.setup(curF3, 140.0f, sr);

    double phase = 0.0;
    float prevFreq = notes[0].freqHz;
    std::uint32_t rngState = 0x13579BDFu;
    auto breathNoise = [&]() -> float {
        rngState = rngState * 1664525u + 1013904223u;
        return (static_cast<float>((rngState >> 16) & 0x7FFFu) / 16384.0f) - 1.0f;
    };

    const double globalAttack = 0.045;
    const double globalRelease = std::min(0.14, totalDur * 0.35);
    double globalTime = 0.0;

    for (std::size_t nIdx = 0; nIdx < notes.size(); ++nIdx) {
        const SustainNote& note = notes[nIdx];
        const std::size_t noteSamples = static_cast<std::size_t>(note.durationSec * sr);
        float targetF1 = 730.0f, targetF2 = 1090.0f, targetF3 = 2440.0f;
        vowelFormants(note.vowel, targetF1, targetF2, targetF3);

        for (std::size_t i = 0; i < noteSamples; ++i) {
            const double tNote = static_cast<double>(i) / static_cast<double>(sr);
            const double tRem = totalDur - globalTime;

            // Transition fluide des formants (evite les sauts secs entre voyelles)
            const float morph = 0.012f;
            curF1 += (targetF1 - curF1) * morph;
            curF2 += (targetF2 - curF2) * morph;
            curF3 += (targetF3 - curF3) * morph;
            if ((i & 31u) == 0u) {
                r1.setup(curF1, 75.0f, sr);
                r2.setup(curF2, 100.0f, sr);
                r3.setup(curF3, 140.0f, sr);
            }

            // Glissando (portamento) vers la note cible
            float baseFreq = note.freqHz;
            if (nIdx > 0 && note.glideSec > 0.001f && tNote < static_cast<double>(note.glideSec)) {
                float u = static_cast<float>(tNote / static_cast<double>(note.glideSec));
                u = u * u * (3.0f - 2.0f * u); // smoothstep
                baseFreq = prevFreq + (note.freqHz - prevFreq) * u;
            }

            // Vibrato progressif (arrive en douceur apres le debut de la note)
            float vibRamp = std::min(1.0f, static_cast<float>(tNote / 0.16));
            float vib = 1.0f + note.vibratoDepth * vibRamp *
                        std::sin(2.0f * static_cast<float>(kPi) * note.vibratoFreqHz * static_cast<float>(globalTime));

            phase += static_cast<double>(baseFreq * vib) / static_cast<double>(sr);
            if (phase >= 1.0) phase -= 1.0;

            // Source glottique riche (dent de scie douce + leger souffle d'air)
            float saw = static_cast<float>(2.0 * phase - 1.0);
            float pulse = (phase < 0.35) ? 0.5f : -0.25f;
            float source = (0.70f * saw + 0.24f * pulse + 0.06f * breathNoise());

            float voiced = r1.process(source) * 1.4f +
                           r2.process(source) * 0.9f +
                           r3.process(source) * 0.45f;

            // Enveloppe ADSR globale douce (pas de clic au debut/fin)
            float env = 1.0f;
            if (globalTime < globalAttack) {
                env = static_cast<float>(globalTime / globalAttack);
            } else if (tRem < globalRelease && globalRelease > 0.001) {
                env = static_cast<float>(std::max(0.0, tRem / globalRelease));
            }
            // Legere respiration a chaque attaque de note
            float noteAccent = (tNote < 0.03) ? (0.88f + 0.12f * static_cast<float>(tNote / 0.03)) : 1.0f;

            float out = std::tanh(voiced * 1.6f) * env * noteAccent * 0.85f;
            utt.samples.push_back(static_cast<std::int16_t>(std::clamp(out, -1.0f, 1.0f) * 32767.0f));
            globalTime += 1.0 / static_cast<double>(sr);
        }
        prevFreq = note.freqHz;
    }

    applyEffects(utt.samples, utt.sampleRate, profile.effects);
    return utt;
}

void VoiceSystem::applyEffects(std::vector<std::int16_t>& samples,
                               unsigned int sampleRate,
                               const VoiceEffects& fx) {
    if (samples.empty() || sampleRate == 0) return;

    // 1. Pitch shift simple (+ vibrato optionnel) par re-echantillonnage lineaire
    const bool needResample = (std::abs(fx.pitch - 1.0f) > 0.005f) || fx.enableVibrato;
    if (needResample) {
        const float basePitch = std::clamp(fx.pitch, 0.4f, 2.5f);
        std::vector<std::int16_t> out;
        out.reserve(static_cast<std::size_t>(samples.size() / basePitch) + 1);

        double readPos = 0.0;
        std::size_t idx = 0;
        while (readPos < static_cast<double>(samples.size() - 1)) {
            std::size_t i0 = static_cast<std::size_t>(readPos);
            double frac = readPos - static_cast<double>(i0);
            float s0 = static_cast<float>(samples[i0]);
            float s1 = static_cast<float>(samples[i0 + 1]);
            out.push_back(clampInt16(s0 + (s1 - s0) * static_cast<float>(frac)));

            float step = basePitch;
            if (fx.enableVibrato) {
                double t = static_cast<double>(idx) / static_cast<double>(sampleRate);
                step *= 1.0f + fx.vibratoDepth * static_cast<float>(std::sin(2.0 * kPi * fx.vibratoFreqHz * t));
            }
            readPos += std::max(0.1f, step);
            ++idx;
        }
        samples.swap(out);
    }

    // 2. Effet Robot (modulation en anneau)
    if (fx.enableRobot) {
        for (std::size_t i = 0; i < samples.size(); ++i) {
            double t = static_cast<double>(i) / static_cast<double>(sampleRate);
            float mod = static_cast<float>(std::sin(2.0 * kPi * fx.robotFreqHz * t));
            samples[i] = clampInt16(static_cast<float>(samples[i]) * mod);
        }
    }

    // 3. Bitcrush retro
    if (fx.enableBitcrush) {
        const float steps = static_cast<float>(std::max(2, fx.bitcrushSteps));
        for (auto& s : samples) {
            float norm = static_cast<float>(s) / 32768.0f;
            float crushed = std::round(norm * steps) / steps;
            s = clampInt16(crushed * 32767.0f);
        }
    }

    // 4. Echo simple
    if (fx.enableEcho && fx.echoDelaySec > 0.01f && fx.echoDecay > 0.01f) {
        const std::size_t delaySamples = static_cast<std::size_t>(fx.echoDelaySec * sampleRate);
        const float decay = std::clamp(fx.echoDecay, 0.05f, 0.8f);
        if (delaySamples > 0 && delaySamples < samples.size()) {
            for (std::size_t i = delaySamples; i < samples.size(); ++i) {
                float mixed = static_cast<float>(samples[i]) + static_cast<float>(samples[i - delaySamples]) * decay;
                samples[i] = clampInt16(mixed);
            }
        }
    }

    // 5. Gain final
    if (std::abs(fx.gain - 1.0f) > 0.005f) {
        for (auto& s : samples) {
            s = clampInt16(static_cast<float>(s) * fx.gain);
        }
    }
}

// =========================================================
// LECTURE SFML 3 & LIP-SYNC
// =========================================================

void VoiceSystem::startPlayback(VoiceUtterance&& utterance) {
    m_silentPlaying = false;
    m_silentElapsedSec = 0.0f;

    AudioManager* audio = activeAudio();
    if (audio && audio->isInitialized()) {
        audio->stop(kVoiceSoundName);
        audio->unload(kVoiceSoundName);
    }

    m_currentUtterance = std::move(utterance);

    if (!m_audioAvailable || !audio || !audio->isInitialized() || !m_currentUtterance.valid()) {
        m_silentPlaying = m_currentUtterance.valid();
        m_wasPlaying = m_silentPlaying;
        return;
    }

    // Conversion int16 -> float32 + re-echantillonnage vers kOutputSampleRate (48 kHz)
    // (AudioManager::loadSoundFromMemory ne recopie pas le buffer et lit au taux de l'engine)
    const std::size_t inCount = m_currentUtterance.samples.size();
    const double ratio = static_cast<double>(m_currentUtterance.sampleRate) / static_cast<double>(kOutputSampleRate);
    const std::size_t outCount = static_cast<std::size_t>(static_cast<double>(inCount) / ratio);

    m_floatSamples.clear();
    m_floatSamples.reserve(outCount);
    for (std::size_t i = 0; i < outCount; ++i) {
        double srcPos = static_cast<double>(i) * ratio;
        std::size_t i0 = static_cast<std::size_t>(srcPos);
        if (i0 + 1 < inCount) {
            double frac = srcPos - static_cast<double>(i0);
            float s0 = static_cast<float>(m_currentUtterance.samples[i0]) / 32768.0f;
            float s1 = static_cast<float>(m_currentUtterance.samples[i0 + 1]) / 32768.0f;
            m_floatSamples.push_back(s0 + (s1 - s0) * static_cast<float>(frac));
        } else {
            m_floatSamples.push_back(static_cast<float>(m_currentUtterance.samples[inCount - 1]) / 32768.0f);
        }
    }

    audio->loadSoundFromMemory(kVoiceSoundName,
                               m_floatSamples.data(),
                               m_floatSamples.size(),
                               kOutputSampleRate,
                               1);

    const float vol01 = std::clamp(m_currentUtterance.profile.volume / 100.0f, 0.0f, 1.0f);
    audio->play(kVoiceSoundName, vol01, false);
    m_wasPlaying = true;
}

void VoiceSystem::updateLipSync(float dt) {
    float target = 0.0f;

    if (isSpeaking() && m_currentUtterance.valid()) {
        float offsetSec = 0.0f;
        if (m_silentPlaying) {
            offsetSec = m_silentElapsedSec;
        } else if (AudioManager* audio = activeAudio()) {
            if (audio->isInitialized()) {
                offsetSec = audio->getSoundPosition(kVoiceSoundName);
            }
        }
        std::size_t startIdx = static_cast<std::size_t>(offsetSec * m_currentUtterance.sampleRate);
        const std::size_t window = 512;

        if (startIdx < m_currentUtterance.samples.size()) {
            std::size_t endIdx = std::min(startIdx + window, m_currentUtterance.samples.size());
            double sumSq = 0.0;
            std::size_t count = endIdx - startIdx;
            for (std::size_t i = startIdx; i < endIdx; ++i) {
                double n = static_cast<double>(m_currentUtterance.samples[i]) / 32768.0;
                sumSq += n * n;
            }
            if (count > 0) {
                float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(count)));
                target = std::clamp(rms * 4.5f, 0.0f, 1.0f);
            }
        }
    }

    // Lissage rapide pour eviter une bouche qui clignote
    const float smooth = std::clamp(dt * 18.0f, 0.0f, 1.0f);
    m_mouthOpen += (target - m_mouthOpen) * smooth;
}

} // namespace win