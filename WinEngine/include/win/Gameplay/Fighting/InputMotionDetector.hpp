#pragma once
#include <win/Gameplay/Fighting/Types.hpp>
#include <win/Input/InputManager.hpp>
#include <unordered_set>

namespace win {
namespace Fighting {
// =========================================================
// INPUT MOTION DETECTOR
// =========================================================

class InputMotionDetector {
private:
    InputManager* m_input = nullptr;
    std::vector<MotionInput> m_motions;
    std::vector<std::pair<float, int>> m_directionBuffer;
    std::vector<std::pair<float, int>> m_buttonBuffer;
    float m_bufferTime = 0.3f;
    float m_currentTime = 0.f;

    float m_window = 0.3f;
    bool m_facingRight = true;
    int m_currentDir = 5;
    std::string m_dirActions[4];                 // gauche, droite, haut, bas
    std::vector<std::string> m_buttonActions;    // action i -> bouton i + 1
    std::unordered_map<int, float> m_buttonHeldSince;
    std::unordered_set<int> m_holdFired;
    float m_chargeTime[4] = {0.f, 0.f, 0.f, 0.f};   // arrière, avant, bas, haut
    float m_chargeSaved[4] = {0.f, 0.f, 0.f, 0.f};
    float m_chargeSavedAt[4] = {-1e9f, -1e9f, -1e9f, -1e9f};
    static constexpr float kButtonLeniency = 0.1f;

    int getCurrentDirection8Way() const;
    void refreshWindow();
    void consume();
    bool buttonJustPressed(const std::vector<int>& buttons) const;
    void updateBuffers(float dt);
    bool checkDirectionSequence(const std::vector<int>& sequence, float maxTime, bool requireLast);
    bool checkButtonSequence(const std::vector<int>& sequence, float maxTime);
    bool checkCharge(const MotionInput& motion);
    bool checkHold(const MotionInput& motion);

public:
    InputMotionDetector();

    void setInputManager(InputManager& input) { m_input = &input; }
    void addMotion(const MotionInput& motion);
    void removeMotion(const std::string& moveId);
    void clearMotions();
    void setBufferTime(float seconds);
    void setFacingRight(bool right) { m_facingRight = right; }
    void setDirectionActions(const std::string& left, const std::string& right, const std::string& up, const std::string& down) {
        m_dirActions[0] = left; m_dirActions[1] = right; m_dirActions[2] = up; m_dirActions[3] = down;
    }
    void setButtonActions(const std::vector<std::string>& actions) { m_buttonActions = actions; }   // 1er = bouton 1...

    std::string detectMotion(float dt);
    void reset();
};

} // namespace Fighting
} // namespace win
