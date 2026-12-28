#pragma once

#include "../editors/WinToolsNavigation.hpp"
#include <stdexcept>

namespace win::tools::tests {

inline void testWinToolsStartsAtHomeAndKeepsDestinationsSeparate() {
    WinToolsNavigation navigation;
    if (navigation.current() != WinToolsDestination::Home) {
        throw std::runtime_error("WinTools should start at Home");
    }
    navigation.showAnimation();
    if (navigation.current() != WinToolsDestination::Animation) {
        throw std::runtime_error("Animation should be a separate destination");
    }
    navigation.showHome();
    navigation.showEntityLevel();
    if (navigation.current() != WinToolsDestination::EntityLevel) {
        throw std::runtime_error("Entity / Level should be separate from Animation");
    }
    navigation.showHome();
    if (navigation.current() != WinToolsDestination::Home) {
        throw std::runtime_error("Both workspaces should return to Home");
    }
}

} // namespace win::tools::tests
