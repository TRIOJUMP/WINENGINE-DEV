// win/Input/InputManager.hpp
#pragma once

#include <SFML/Window.hpp>
#include <SFML/Graphics.hpp>
#include <array>
#include <string>
#include <unordered_map>
#include <vector>
#include <functional>
#include <chrono>
#include <fstream>
#include <random>
#include <memory>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <SimpleIni.h>

// Forward déclaration pour SDL3 (évite d'exposer SDL dans le header)
struct SDL_Gamepad;

namespace win {

// =========================================================
// DIRECTIONS 8 DIRECTIONS
// =========================================================
enum class Direction8Way {
    Neutral = 0,
    Up = 1, UpRight = 2, Right = 3, DownRight = 4,
    Down = 5, DownLeft = 6, Left = 7, UpLeft = 8
};

enum class GamepadAxis : uint8_t {
    LeftX, LeftY, RightX, RightY, TriggerL, TriggerR, DpadX, DpadY
};

// Keyboard is a fallback when the selected gamepad has no active direction.
struct DirectionBinding {
    std::array<sf::Keyboard::Key, 4> keyboardKeys{{
        sf::Keyboard::Key::Up, sf::Keyboard::Key::Down,
        sf::Keyboard::Key::Left, sf::Keyboard::Key::Right
    }};
    unsigned int gamepadId = 0;
    bool useKeyboard = true;
    bool useGamepad = true;
    bool useDpad = true;
    bool useLeftStick = true;
};

// =========================================================
// RACCOURCIS CLAVIER
// =========================================================
enum class KeyShortcut {
    None,
    Ctrl_C, Ctrl_V, Ctrl_X, Ctrl_Z, Ctrl_Y, Ctrl_A, Ctrl_S, Ctrl_O,
    Ctrl_N, Ctrl_Q, Ctrl_W, Ctrl_E, Ctrl_R, Ctrl_T, Ctrl_P, Ctrl_F5,
    Alt_Tab, Alt_F4, Alt_Enter,
    Shift_Tab, Shift_Delete, Shift_F11,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
    Space, Enter, Escape, Tab, Backspace, Delete, Insert, PrintScreen, Pause,
    Up, Down, Left, Right,
    Home, End, PageUp, PageDown
};

// =========================================================
// GAMEPAD MAPPING (pour remappage personnalisé)
// =========================================================
struct GamepadAxisMapping {
    GamepadAxis source = GamepadAxis::LeftX;
    bool inverted = false;
};

struct GamepadMapping {
    std::string name;
    // Action name -> SDL-standardized gamepad button index.
    std::unordered_map<std::string, unsigned int> actions;
    std::string gamepadId;
    // Logical axis -> source axis and optional sign inversion.
    std::array<GamepadAxisMapping, 8> axes{{
        {GamepadAxis::LeftX, false},
        {GamepadAxis::LeftY, false},
        {GamepadAxis::RightX, false},
        {GamepadAxis::RightY, false},
        {GamepadAxis::TriggerL, false},
        {GamepadAxis::TriggerR, false},
        {GamepadAxis::DpadX, false},
        {GamepadAxis::DpadY, false}
    }};
};

// =========================================================
// STRUCTURES
// =========================================================

struct TimedInput {
    sf::Keyboard::Key key = sf::Keyboard::Key::Unknown;
    sf::Mouse::Button mouseButton = sf::Mouse::Button::Left;
    sf::Mouse::Wheel mouseWheel = sf::Mouse::Wheel::Vertical;
    unsigned int gamepadButton = 0;
    int gamepadId = 0;
    GamepadAxis gamepadAxis = GamepadAxis::LeftX;
    float axisValue = 0.f;
    float wheelDelta = 0.f;
    Direction8Way direction = Direction8Way::Neutral;
    float timestamp = 0.f;
    uint64_t seqId = 0;
    bool isKeyboard = false;
    bool isMouse = false;
    bool isMouseWheel = false;
    bool isGamepad = false;
    bool isGamepadAxis = false;
    bool isDirection = false;
    bool isPressed = false;

    nlohmann::json toJson() const;
    static TimedInput fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section, int index) const;
    static TimedInput fromIni(CSimpleIniA& ini, const std::string& section, int index);
};

struct InputEvent {
    enum class Type {
        KeyPressed, KeyReleased,
        MousePressed, MouseReleased,
        GamepadPressed, GamepadReleased,
        GamepadConnected, GamepadDisconnected,
        MouseWheelScrolled
    };

    Type type = Type::KeyPressed;
    int code = 0;
    int gamepadId = 0;
    float timestamp = 0.f;
    float value = 0.f;

    nlohmann::json toJson() const;
    static InputEvent fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section, int index) const;
    static InputEvent fromIni(CSimpleIniA& ini, const std::string& section, int index);
};

struct ComboElement {
    enum class Type {
        Key, Direction, AnyKey, AnyDirection, Hold, Release,
        MouseButton, GamepadButton, MouseWheel
    };
    Type type = Type::Key;
    sf::Keyboard::Key key = sf::Keyboard::Key::Unknown;
    sf::Mouse::Button mouseButton = sf::Mouse::Button::Left;
    sf::Mouse::Wheel mouseWheel = sf::Mouse::Wheel::Vertical;
    unsigned int gamepadButton = 0;
    int gamepadId = 0;
    int wheelSign = 1;
    Direction8Way direction = Direction8Way::Neutral;
    float maxTime = 0.3f;
    float holdTime = 0.f;
    bool optional = false;

    std::string toString() const;
    nlohmann::json toJson() const;
    static ComboElement fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section, int index) const;
    static ComboElement fromIni(CSimpleIniA& ini, const std::string& section, int index);
};

struct Combo {
    std::string id;
    std::string name;
    std::vector<ComboElement> sequence;
    std::function<void()> onTrigger;
    std::function<void(float)> onProgress;
    int priority = 0;
    bool cancelable = true;
    bool once = true;
    float maxTotalTime = 1.f;
    std::vector<std::string> requiredTags;

    std::string getSequenceString() const;
    nlohmann::json toJson() const;
    static Combo fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    static Combo fromIni(CSimpleIniA& ini, const std::string& section);
};

struct ReplayFrame {
    uint32_t frameNumber = 0;
    float deltaTime = 0.f;
    std::vector<TimedInput> inputs;
    std::vector<InputEvent> events;
    uint32_t randomSeed = 0;

    nlohmann::json toJson() const;
    static ReplayFrame fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section, int index) const;
    static ReplayFrame fromIni(CSimpleIniA& ini, const std::string& section, int index);
};

struct ReplayMetadata {
    std::string gameVersion;
    std::string sceneName;
    std::chrono::system_clock::time_point startTime;
    float totalDuration = 0.f;
    uint32_t totalFrames = 0;
    uint32_t inputCount = 0;
    std::string playerName;
    int playerLevel = 1;

    nlohmann::json toJson() const;
    static ReplayMetadata fromJson(const nlohmann::json& j);
    void toIni(CSimpleIniA& ini, const std::string& section) const;
    static ReplayMetadata fromIni(CSimpleIniA& ini, const std::string& section);
};

struct InputCallbacks {
    std::function<void(sf::Keyboard::Key)> onKeyPressed;
    std::function<void(sf::Keyboard::Key)> onKeyReleased;
    std::function<void(sf::Mouse::Button)> onMousePressed;
    std::function<void(sf::Mouse::Button)> onMouseReleased;
    std::function<void(int, unsigned int)> onGamepadButtonPressed;
    std::function<void(int, unsigned int)> onGamepadButtonReleased;
    std::function<void(int)> onGamepadConnected;
    std::function<void(int)> onGamepadDisconnected;
    std::function<void(const std::string&)> onAnyKey;
    std::function<void(const std::string&)> onComboTriggered;
    std::function<void(const ReplayFrame&)> onFrameRecorded;
    std::function<void(const ReplayFrame&)> onFramePlayed;
};

enum class ReplayMode { None, Recording, Playing, Paused };

// =========================================================
// INPUT MANAGER (SFML 3 + SDL3 Gamepads)
// =========================================================
class InputManager {
private:
    // Clavier/Souris
    std::unordered_map<sf::Keyboard::Key, bool> m_current;
    std::unordered_map<sf::Keyboard::Key, bool> m_previous;
    std::unordered_map<sf::Mouse::Button, bool> m_currentMouse;
    std::unordered_map<sf::Mouse::Button, bool> m_previousMouse;
    int m_mouseX = 0, m_mouseY = 0;
    int m_lastMouseX = 0, m_lastMouseY = 0;
    bool m_firstMouseUpdate = true;
    bool m_windowFocused = true;
    sf::Vector2f m_mouseDelta;

    // Manettes (avec gestion SDL3)
    struct GamepadState {
        std::unordered_map<unsigned int, bool> buttonCurrent;
        std::unordered_map<unsigned int, bool> buttonPrevious;

        float axisLeft_X = 0.f, axisLeft_Y = 0.f;
        float axisRight_X = 0.f, axisRight_Y = 0.f;
        float axisTriggerL = 0.f, axisTriggerR = 0.f;

        float dpadX = 0.f, dpadY = 0.f;
        float dpadXPrev = 0.f, dpadYPrev = 0.f;
        std::array<float, 8> axisPrevious{};

        bool connected = false;
        std::string name;
        std::string guid;
        bool isPlayStation = false;
        bool isNintendo = false;
        bool isXbox = false;
        bool invertLeftY = false;
        bool invertRightY = false;

        // Handle SDL3
        SDL_Gamepad* sdlHandle = nullptr;
        uint32_t sdlId = 0;
    };
    struct InjectedGamepadState {
        std::unordered_map<unsigned int, bool> buttonCurrent;
        std::unordered_map<unsigned int, bool> buttonPrevious;
        std::array<float, 8> axisCurrent{};
        std::array<float, 8> axisPrevious{};
        std::array<bool, 8> axisSet{};
        bool connected = false;
    };
    GamepadState m_gamepads[8];
    GamepadState m_replayGamepads[8];
    GamepadState m_previousReplayGamepads[8];
    InjectedGamepadState m_injectedGamepads[8];
    std::unordered_map<sf::Keyboard::Key, bool> m_injectedKeyCurrent;
    std::unordered_map<sf::Keyboard::Key, bool> m_injectedKeyPrevious;
    std::unordered_map<sf::Mouse::Button, bool> m_injectedMouseCurrent;
    std::unordered_map<sf::Mouse::Button, bool> m_injectedMousePrevious;
    std::vector<TimedInput> m_pendingInjectedInputs;
    std::vector<TimedInput> m_frameInjectedInputs;
    std::vector<InputEvent> m_pendingWheelEvents;

    // Gamepad Remapping
    bool m_isRemapping = false;
    std::string m_remappingAction;
    unsigned int m_remappingGamepadId = 0;
    std::unordered_map<unsigned int, GamepadMapping> m_customMappings;

    std::unordered_map<std::string, sf::Keyboard::Key> m_bindings;
    std::unordered_map<std::string, unsigned int> m_buttonBindings;
    float m_deadzone = 15.f;
    DirectionBinding m_directionBinding;
    bool m_isKeyboardRemapping = false;
    std::string m_keyboardRemappingAction;

    // Buffer
    std::vector<TimedInput> m_inputBuffer;
    float m_bufferDuration = 0.5f;
    float m_currentTime = 0.f;
    uint64_t m_nextInputSeq = 1;
    Direction8Way m_lastDirection = Direction8Way::Neutral;

    // Combos
    std::unordered_map<std::string, Combo> m_combos;
    std::unordered_map<std::string, float> m_comboProgress;
    std::unordered_map<std::string, float> m_comboStartTime;
    std::unordered_map<std::string, float> m_comboStepTime;
    std::unordered_map<std::string, size_t> m_comboStepIndex;
    std::unordered_map<std::string, uint64_t> m_comboLastSeqId;
    std::unordered_map<std::string, float> m_comboHoldTimer;
    std::unordered_map<std::string, float> m_comboLastTriggerTime;
    std::vector<std::pair<std::string, float>> m_pendingComboProgress;
    std::vector<std::string> m_playerTags;

    // Raccourcis
    std::unordered_map<KeyShortcut, std::function<void()>> m_shortcuts;
    std::unordered_map<KeyShortcut, bool> m_shortcutPressed;

    // Flags "any"
    bool m_anyKeyPressed = false, m_anyKeyReleased = false;
    bool m_anyMousePressed = false, m_anyMouseReleased = false;
    bool m_anyGamepadPressed = false, m_anyGamepadReleased = false;
    sf::Keyboard::Key m_lastKeyPressed = sf::Keyboard::Key::Unknown;
    sf::Mouse::Button m_lastMousePressed = sf::Mouse::Button::Left;
    unsigned int m_lastGamepadButton = 0;
    int m_lastGamepadId = -1;

    // Callbacks
    InputCallbacks m_callbacks;
    std::vector<InputEvent> m_eventQueue;

    // Texte
    std::string m_textInput;
    bool m_textActive = false, m_textChanged = false;
    size_t m_maxLength = 64;

    // Replay
    ReplayMode m_replayMode = ReplayMode::None;
    std::vector<ReplayFrame> m_recordedFrames;
    std::vector<ReplayFrame> m_loadedReplay;
    size_t m_currentFrameIndex = 0;
    float m_frameAccumulator = 0.f;
    float m_targetFrameTime = 1.f / 60.f;
    uint32_t m_currentFrameNumber = 0;
    float m_recordingStartTime = 0.f;
    ReplayMetadata m_replayMetadata;
    std::mt19937 m_replayRng;
    uint32_t m_initialRandomSeed = 0;
    std::function<void()> m_onReplayStart;
    std::function<void()> m_onReplayEnd;
    std::function<void(uint32_t, uint32_t)> m_onReplayProgress;

    // Blocage des inputs
    bool m_inputsBlocked = false;

    // Méthodes privées
    void addToBuffer(TimedInput input);
    void clearOldBuffer();
    void notifyCallbacks(const InputEvent& event);
    void recordCurrentFrame(float dt);
    void applyFrame(const ReplayFrame& frame);
    void updateRandomSeed();
    bool checkComboElement(const ComboElement& element, const TimedInput& input);
    bool checkComboSequence(const Combo& combo, float dt);
    void updateCombos(float dt);
    void updateShortcuts();
    void updateMouseDelta();
    void updateKeyboardAndMouse();
    void updateGamepads();
    void updateInjectedInputs();
    bool isKeyDown(sf::Keyboard::Key key) const;
    bool isMouseDown(sf::Mouse::Button button) const;
    const GamepadState* gamepadState(unsigned int id) const;
    bool gamepadActionButton(const std::string& action, unsigned int id,
                             unsigned int& button) const;
    float mappedGamepadAxis(unsigned int id, GamepadAxis axis,
                            bool previous = false) const;

public:
    InputManager();
    ~InputManager();
    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;
    InputManager(InputManager&&) = delete;
    InputManager& operator=(InputManager&&) = delete;

    // Blocage des inputs
    void setInputsBlocked(bool blocked) { m_inputsBlocked = blocked; }
    bool areInputsBlocked() const { return m_inputsBlocked; }

    // Raccourcis
    void bindShortcut(KeyShortcut shortcut, std::function<void()> callback);
    void unbindShortcut(KeyShortcut shortcut);
    bool isShortcutPressed(KeyShortcut shortcut) const;
    void clearShortcuts();
    void bindCommonShortcuts();
    void bindEditorShortcuts();
    void bindDebugShortcuts();

    // Clavier
    void bind(const std::string& action, sf::Keyboard::Key key);
    void unbind(const std::string& action);
    bool isActionPressed(const std::string& action) const;
    bool isActionHeld(const std::string& action) const;
    bool isActionReleased(const std::string& action) const;
    bool isKeyPressed(sf::Keyboard::Key key) const;
    bool isKeyHeld(sf::Keyboard::Key key) const;
    bool isKeyReleased(sf::Keyboard::Key key) const;

    // Événements "juste pressé/relâché" (via file d'événements)
    bool isKeyJustPressed(sf::Keyboard::Key key) const;
    bool isKeyJustReleased(sf::Keyboard::Key key) const;
    bool isMouseJustPressed(sf::Mouse::Button button) const;
    bool isMouseJustReleased(sf::Mouse::Button button) const;
    bool isAnyKeyJustPressed() const;
    bool isAnyKeyJustReleased() const;
    bool isAnyMouseJustPressed() const;
    bool isAnyMouseJustReleased() const;

    // Any Input
    bool isAnyKeyPressed() const { return !m_inputsBlocked && m_anyKeyPressed; }
    bool isAnyKeyReleased() const { return !m_inputsBlocked && m_anyKeyReleased; }
    sf::Keyboard::Key getLastKeyPressed() const { return m_lastKeyPressed; }
    bool isAnyMousePressed() const { return !m_inputsBlocked && m_anyMousePressed; }
    bool isAnyMouseReleased() const { return !m_inputsBlocked && m_anyMouseReleased; }
    sf::Mouse::Button getLastMousePressed() const { return m_lastMousePressed; }
    bool isAnyGamepadPressed() const { return !m_inputsBlocked && m_anyGamepadPressed; }
    bool isAnyGamepadReleased() const { return !m_inputsBlocked && m_anyGamepadReleased; }
    unsigned int getLastGamepadButton() const { return m_lastGamepadButton; }
    int getLastGamepadId() const { return m_lastGamepadId; }
    bool isAnyInputPressed() const;

    // Buffer
    void setBufferDuration(float seconds) { m_bufferDuration = seconds; }
    float getBufferDuration() const { return m_bufferDuration; }
    void clearInputBuffer();
    const std::vector<TimedInput>& getInputBuffer() const { return m_inputBuffer; }
    std::vector<TimedInput> getInputsSince(float seconds) const;
    bool wasKeyPressedInBuffer(sf::Keyboard::Key key, float seconds) const;
    bool wasSequenceInBuffer(const std::vector<sf::Keyboard::Key>& sequence, float seconds) const;

    // Combos
    void addCombo(const Combo& combo);
    void removeCombo(const std::string& id);
    bool hasCombo(const std::string& id) const;
    Combo* getCombo(const std::string& id);
    void clearCombos();
    Combo& createCombo(const std::string& id, const std::string& name);
    Combo& addKeyElement(Combo& combo, sf::Keyboard::Key key, float maxTime = 0.3f, bool optional = false);
    Combo& addDirectionElement(Combo& combo, Direction8Way dir, float maxTime = 0.3f, bool optional = false);
    Combo& addAnyKeyElement(Combo& combo, float maxTime = 0.3f, bool optional = false);
    Combo& addHoldElement(Combo& combo, sf::Keyboard::Key key, float holdTime, bool optional = false);
    Combo& addReleaseElement(Combo& combo, sf::Keyboard::Key key, bool optional = false);
    Combo& addMouseButtonElement(Combo& combo, sf::Mouse::Button button,
                                 float maxTime = 0.3f, bool optional = false);
    Combo& addGamepadButtonElement(Combo& combo, unsigned int gamepadId,
                                   unsigned int button, float maxTime = 0.3f,
                                   bool optional = false);
    Combo& addMouseWheelElement(Combo& combo, sf::Mouse::Wheel wheel, int sign,
                                float maxTime = 0.3f, bool optional = false);
    void addPlayerTag(const std::string& tag);
    void removePlayerTag(const std::string& tag);
    bool hasPlayerTag(const std::string& tag) const;
    void clearPlayerTags();
    Direction8Way getCurrentDirection() const;
    std::string getDirectionName(Direction8Way dir) const;
    void setDirectionBinding(const DirectionBinding& binding);
    DirectionBinding getDirectionBinding() const { return m_directionBinding; }

    // Souris
    bool isMousePressed(sf::Mouse::Button button) const;
    bool isMouseHeld(sf::Mouse::Button button) const;
    bool isMouseReleased(sf::Mouse::Button button) const;
    sf::Vector2i getMousePosition() const;
    sf::Vector2f getMousePositionWorld(const sf::RenderWindow& window) const;
    sf::Vector2f getMouseDelta() const;
    void resetMouseDelta();

    // Texte
    void startTextInput(size_t maxLength = 64);
    void stopTextInput();
    void clearText();
    void setText(const std::string& text);
    const std::string& getText() const;
    bool textChanged() const;
    bool isTextActive() const;

    // Manette - Boutons
    void bindButton(const std::string& action, unsigned int button);
    void setDeadzone(float deadzone);
    bool isGamepadConnected(unsigned int id = 0) const;
    std::string getGamepadName(unsigned int id = 0) const;
    bool rumbleGamepad(unsigned int id, uint16_t lowFrequency,
                       uint16_t highFrequency, uint32_t durationMs);
    int getConnectedGamepadsCount() const;
    std::vector<int> getConnectedGamepadIds() const;
    bool isButtonPressed(unsigned int button, unsigned int id = 0) const;
    bool isButtonHeld(unsigned int button, unsigned int id = 0) const;
    bool isButtonReleased(unsigned int button, unsigned int id = 0) const;
    bool isGamepadActionPressed(const std::string& action, unsigned int id = 0) const;
    bool isGamepadActionHeld(const std::string& action, unsigned int id = 0) const;
    bool isGamepadActionReleased(const std::string& action, unsigned int id = 0) const;

    // Manette - Axes analogiques
    float getLeftX(unsigned int id = 0) const;
    float getLeftY(unsigned int id = 0) const;
    float getRightX(unsigned int id = 0) const;
    float getRightY(unsigned int id = 0) const;
    float getTriggerL(unsigned int id = 0) const;
    float getTriggerR(unsigned int id = 0) const;
    sf::Vector2f getLeftStick(unsigned int id = 0) const;
    sf::Vector2f getRightStick(unsigned int id = 0) const;

    // Manette - D-Pad (valeurs brutes)
    float getDpadX(unsigned int id = 0) const;
    float getDpadY(unsigned int id = 0) const;

    // Manette - Directions simples (D-Pad OU Stick combinés)
    bool isGamepadLeft(unsigned int id = 0) const;
    bool isGamepadRight(unsigned int id = 0) const;
    bool isGamepadUp(unsigned int id = 0) const;
    bool isGamepadDown(unsigned int id = 0) const;

    // Manette - Directions Pressed/Held/Released (D-Pad uniquement)
    bool isDpadLeftPressed(unsigned int id = 0) const;
    bool isDpadLeftHeld(unsigned int id = 0) const;
    bool isDpadLeftReleased(unsigned int id = 0) const;
    bool isDpadRightPressed(unsigned int id = 0) const;
    bool isDpadRightHeld(unsigned int id = 0) const;
    bool isDpadRightReleased(unsigned int id = 0) const;
    bool isDpadUpPressed(unsigned int id = 0) const;
    bool isDpadUpHeld(unsigned int id = 0) const;
    bool isDpadUpReleased(unsigned int id = 0) const;
    bool isDpadDownPressed(unsigned int id = 0) const;
    bool isDpadDownHeld(unsigned int id = 0) const;
    bool isDpadDownReleased(unsigned int id = 0) const;

    // Manette - Nom des boutons (version SDL3)
    std::string getGamepadButtonName(unsigned int id, unsigned int button) const;

    // =====================================================
    // GAMEPAD REMAPPING (personnalisé)
    // =====================================================
    bool saveGamepadMappings(const std::string& filePath) const;
    bool loadGamepadMappings(const std::string& filePath);
    void setGamepadMapping(unsigned int id, const GamepadMapping& mapping);
    GamepadMapping getGamepadMapping(unsigned int id) const;
    // Per-slot action and logical-axis configuration; source axes remain SDL-standardized.
    void bindGamepadAction(unsigned int id, const std::string& action, unsigned int button);
    void setGamepadAxisMapping(unsigned int id, GamepadAxis target, GamepadAxis source,
                               bool inverted = false);
    void clearGamepadMapping(unsigned int id);
    // Kept for source compatibility; device names do not select a profile.
    GamepadMapping getDefaultMapping(const std::string& gamepadName) const;
    void startRemapping(const std::string& action, unsigned int gamepadId = 0);
    void stopRemapping();
    void startKeyboardRemapping(const std::string& action);
    void stopKeyboardRemapping();
    bool isKeyboardRemapping() const { return m_isKeyboardRemapping; }
    std::string getKeyboardRemappingAction() const { return m_keyboardRemappingAction; }
    bool isRemapping() const { return m_isRemapping; }
    std::string getRemappingAction() const { return m_remappingAction; }
    bool isGamepadSupported(unsigned int id) const;
    std::vector<std::string> getSupportedGamepadNames() const;
    GamepadMapping getXboxMapping() const;
    GamepadMapping getPlayStationMapping() const;
    GamepadMapping getNintendoMapping() const;
    GamepadMapping getGenericMapping() const;

    // Replay
    void startRecording(const ReplayMetadata& metadata = {});
    void stopRecording();
    bool saveReplay(const std::string& filePath);
    bool loadReplay(const std::string& filePath);
    void startPlayback();
    void pausePlayback();
    void resumePlayback();
    void stopPlayback();
    void seekToFrame(uint32_t frame);
    void seekToTime(float seconds);
    ReplayMode getReplayMode() const { return m_replayMode; }
    bool isRecording() const { return m_replayMode == ReplayMode::Recording; }
    bool isPlaying() const { return m_replayMode == ReplayMode::Playing; }
    bool isReplayPaused() const { return m_replayMode == ReplayMode::Paused; }
    uint32_t getCurrentReplayFrame() const { return m_currentFrameNumber; }
    uint32_t getTotalReplayFrames() const { return (uint32_t)m_loadedReplay.size(); }
    float getReplayProgress() const;
    void setTargetFrameRate(float fps);
    float getTargetFrameRate() const;
    void setOnReplayStart(std::function<void()> callback) { m_onReplayStart = callback; }
    void setOnReplayEnd(std::function<void()> callback) { m_onReplayEnd = callback; }
    void setOnReplayProgress(std::function<void(uint32_t,uint32_t)> callback) { m_onReplayProgress = callback; }
    bool exportReplayToJson(const std::string& filePath);
    bool importReplayFromJson(const std::string& filePath);
    std::string getReplayAsJson() const;
    bool loadReplayFromJsonString(const std::string& jsonString);

    // INI
    bool saveBindingsToIni(const std::string& filePath);
    bool loadBindingsFromIni(const std::string& filePath);
    bool saveCombosToIni(const std::string& filePath);
    bool loadCombosFromIni(const std::string& filePath);
    bool saveReplayToIni(const std::string& filePath);
    bool loadReplayFromIni(const std::string& filePath);
    bool saveShortcutsToIni(const std::string& filePath);
    bool loadShortcutsFromIni(const std::string& filePath);
    void toIni(CSimpleIniA& ini) const;
    void fromIni(CSimpleIniA& ini);

    // Callbacks
    void setCallbacks(const InputCallbacks& callbacks);
    void onAnyKey(std::function<void(const std::string&)> callback);
    void onComboTriggered(std::function<void(const std::string&)> callback);
    void onGamepadConnection(std::function<void(int,bool)> callback);

    // Debug
    void debugGamepadAxes(unsigned int id = 0) const;
    void debugAllGamepadInputs(unsigned int id = 0) const;

    // Update
    void handleEvents(const sf::Event& event);
    // Applied on the next live update. Button/key state is combined with hardware
    // state, injected axes override their matching axis, and hardware events/callbacks
    // remain physical-only. Injection is rejected during replay playback.
    bool injectInput(const TimedInput& input);
    void clearInjectedInputs();
    void update(float dt);
    void update();
    void updateReplay(float dt);
    const std::vector<InputEvent>& getPendingEvents() const { return m_eventQueue; }
    void clearPendingEvents();
    uint32_t getRandomSeed() const { return m_initialRandomSeed; }
    void setRandomSeed(uint32_t seed);
};

} // namespace win