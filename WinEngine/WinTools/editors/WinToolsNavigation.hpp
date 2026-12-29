#pragma once

#include <algorithm>
#include <vector>

namespace win::tools {

enum class WinToolsDestination {
    Home,
    Animation,
    EntityLevel,
    Entity,
    FightingCharacter,
    AudioBank,
    Particles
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
    }
    return "Accueil";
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

private:
    WinToolsDestination m_current = WinToolsDestination::Home;
    std::vector<WinToolsDestination> m_openTabs;
};

} // namespace win::tools
