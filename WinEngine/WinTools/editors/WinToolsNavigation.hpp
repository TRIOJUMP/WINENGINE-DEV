#pragma once

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace win::tools {

enum class WinToolsDestination {
    Home,
    Animation,
    EntityLevel,
    Entity,
    FightingCharacter,
    AudioBank,
    Particles,
    DataStudio
};

inline const char* destinationTabLabel(WinToolsDestination dest) noexcept {
    switch (dest) {
    case WinToolsDestination::Home: return "Accueil";
    case WinToolsDestination::Animation: return "Animation";
    case WinToolsDestination::EntityLevel: return "Niveau Tiled";
    case WinToolsDestination::Entity: return "Entite";
    case WinToolsDestination::FightingCharacter: return "FightingCharacter";
    case WinToolsDestination::AudioBank: return "Banque Audio";
    case WinToolsDestination::Particles: return "Particules / VFX";
    case WinToolsDestination::DataStudio: return "Donnees & Custom";
    }
    return "Accueil";
}

// Fichiers déposés depuis l'explorateur : le type est déduit du nom.
enum class DroppedFileKind { Image, TiledMap, Animation, Entity, Fighter, Audio, Particles, DataStudio, Unknown };

inline DroppedFileKind classifyDroppedFile(const std::filesystem::path& path) {
    std::string name = path.filename().u8string();
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto endsWith = [&name](std::string_view suffix) {
        return name.size() > suffix.size() &&
               name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
    };
    for (const char* ext : {".png", ".jpg", ".jpeg", ".bmp", ".tga"}) {
        if (endsWith(ext)) return DroppedFileKind::Image;
    }
    if (endsWith(".tmx")) return DroppedFileKind::TiledMap;
    if (endsWith(".anim.json") || endsWith(".wta.json")) return DroppedFileKind::Animation;
    if (endsWith(".wtentity.json")) return DroppedFileKind::Entity;
    if (endsWith(".fighter.json")) return DroppedFileKind::Fighter;
    for (const char* suffix : {".wtdata.json", ".wtdialogue.json", ".wtln.json",
                               ".wtquest.json", ".wtach.json", ".wttfx.json",
                               ".wtcustom.json"}) {
        if (endsWith(suffix)) return DroppedFileKind::DataStudio;
    }
    for (const char* ext : {".wav", ".ogg", ".flac", ".mp3"}) {
        if (endsWith(ext)) return DroppedFileKind::Audio;
    }
    if (endsWith(".ini")) return DroppedFileKind::Particles;
    return DroppedFileKind::Unknown;
}

class WinToolsNavigation {
public:
    WinToolsDestination current() const noexcept { return m_current; }
    const std::vector<WinToolsDestination>& openTabs() const noexcept { return m_openTabs; }

    bool isOpen(WinToolsDestination dest) const noexcept {
        if (dest == WinToolsDestination::Home) return true;
        return std::find(m_openTabs.begin(), m_openTabs.end(), dest) != m_openTabs.end();
    }

    void openTab(WinToolsDestination dest) {
        if (dest != WinToolsDestination::Home && !isOpen(dest)) {
            m_openTabs.push_back(dest);
        }
        m_current = dest;
    }

    void closeTab(WinToolsDestination dest) {
        if (dest == WinToolsDestination::Home) return;
        const auto it = std::find(m_openTabs.begin(), m_openTabs.end(), dest);
        if (it == m_openTabs.end()) return;
        const std::size_t idx = static_cast<std::size_t>(it - m_openTabs.begin());
        m_openTabs.erase(it);
        if (m_current == dest) {
            if (m_openTabs.empty()) {
                m_current = WinToolsDestination::Home;
            } else {
                const std::size_t nextIdx = idx >= m_openTabs.size() ? m_openTabs.size() - 1 : idx;
                m_current = m_openTabs[nextIdx];
            }
        }
    }

    void showHome() noexcept { m_current = WinToolsDestination::Home; }
    void showAnimation() { openTab(WinToolsDestination::Animation); }
    void showEntityLevel() { openTab(WinToolsDestination::EntityLevel); }
    void showEntity() { openTab(WinToolsDestination::Entity); }
    void showFightingCharacter() { openTab(WinToolsDestination::FightingCharacter); }
    void showAudioBank() { openTab(WinToolsDestination::AudioBank); }
    void showParticles() { openTab(WinToolsDestination::Particles); }
    void showDataStudio() { openTab(WinToolsDestination::DataStudio); }

private:
    WinToolsDestination m_current = WinToolsDestination::Home;
    std::vector<WinToolsDestination> m_openTabs;
};

} // namespace win::tools
