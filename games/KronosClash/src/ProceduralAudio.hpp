#pragma once

#include <win/Audio/AudioManager.hpp>
#include <string>
#include <vector>

namespace kronos {

// Genere et enregistre des bruitages PCM synthetiques directement dans win::AudioManager
// afin que le jeu fonctionne avec du son des le premier lancement, sans fichiers .wav externes.
class ProceduralAudio {
public:
    static void registerAllSFX(win::AudioManager& audio);

private:
    static void uploadMonoToStereo(win::AudioManager& audio,
                                   const std::string& name,
                                   const std::vector<float>& mono,
                                   int sampleRate);
};

} // namespace kronos
