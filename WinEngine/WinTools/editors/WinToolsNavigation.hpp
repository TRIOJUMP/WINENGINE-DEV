#pragma once

namespace win::tools {

enum class WinToolsDestination {
    Home,
    Animation,
    EntityLevel
};

class WinToolsNavigation {
public:
    WinToolsDestination current() const noexcept { return m_current; }
    void showHome() noexcept { m_current = WinToolsDestination::Home; }
    void showAnimation() noexcept { m_current = WinToolsDestination::Animation; }
    void showEntityLevel() noexcept { m_current = WinToolsDestination::EntityLevel; }

private:
    WinToolsDestination m_current = WinToolsDestination::Home;
};

} // namespace win::tools
