#pragma once
#include <iostream>
#include <functional>

namespace win {

// État du timer
enum class TimerState {
    Running,    // En cours
    Paused,     // En pause
    Stopped,    // Arrêté
    Finished    // Terminé
};

struct Timer {
    float duration = 0.f;
    float elapsed = 0.f;
    bool repeat = false;
    TimerState state = TimerState::Running;
    std::function<void()> callBack;
};

} // namespace win
