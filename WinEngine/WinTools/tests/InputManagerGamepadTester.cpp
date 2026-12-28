#include <win/Input/InputManager.hpp>

#include <SDL3/SDL.h>
#include <imgui-SFML.h>
#include <imgui.h>
#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

struct GamepadDevice {
    SDL_JoystickID id = 0;
    SDL_Gamepad* handle = nullptr;
    std::string name;
    SDL_GamepadType type = SDL_GAMEPAD_TYPE_UNKNOWN;
};

struct JoystickInfo {
    SDL_JoystickID id = 0;
    std::string name;
    std::string gamepadName;
    SDL_GamepadType type = SDL_GAMEPAD_TYPE_UNKNOWN;
    Uint16 vendor = 0;
    Uint16 product = 0;
};

struct AxisInfo {
    const char* name;
    SDL_GamepadAxis axis;
    bool trigger;
};

constexpr std::array<AxisInfo, 6> SDL_AXES{{
    {"LeftX", SDL_GAMEPAD_AXIS_LEFTX, false},
    {"LeftY", SDL_GAMEPAD_AXIS_LEFTY, false},
    {"RightX", SDL_GAMEPAD_AXIS_RIGHTX, false},
    {"RightY", SDL_GAMEPAD_AXIS_RIGHTY, false},
    {"TriggerL", SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true},
    {"TriggerR", SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true}
}};

constexpr std::array<const char*, 8> AXIS_NAMES{{
    "LeftX", "LeftY", "RightX", "RightY",
    "TriggerL", "TriggerR", "DpadX", "DpadY"
}};

std::string buttonName(SDL_GamepadButton button) {
    switch (button) {
        case SDL_GAMEPAD_BUTTON_SOUTH: return "South";
        case SDL_GAMEPAD_BUTTON_EAST: return "East";
        case SDL_GAMEPAD_BUTTON_WEST: return "West";
        case SDL_GAMEPAD_BUTTON_NORTH: return "North";
        case SDL_GAMEPAD_BUTTON_BACK: return "Back";
        case SDL_GAMEPAD_BUTTON_GUIDE: return "Guide";
        case SDL_GAMEPAD_BUTTON_START: return "Start";
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "L3";
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "L1";
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "R1";
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-pad Up";
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-pad Down";
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-pad Left";
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad Right";
        case SDL_GAMEPAD_BUTTON_MISC1: return "Misc 1";
        case SDL_GAMEPAD_BUTTON_TOUCHPAD: return "Touchpad";
        default: return "Button " + std::to_string(static_cast<int>(button));
    }
}

float normalizedAxis(Sint16 value, bool trigger) {
    const float divisor = trigger || value >= 0 ? 32767.f : 32768.f;
    return std::clamp(static_cast<float>(value) / divisor, trigger ? 0.f : -1.f, 1.f);
}

bool refreshGamepads(std::vector<GamepadDevice>& devices, std::string& error) {
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (!ids && count > 0) {
        error = std::string("SDL_GetGamepads failed: ") + SDL_GetError();
        return false;
    }
    error.clear();

    std::vector<SDL_JoystickID> currentIds;
    if (ids) currentIds.assign(ids, ids + count);
    SDL_free(ids);

    bool changed = currentIds.size() != devices.size();
    if (!changed) {
        for (size_t i = 0; i < currentIds.size(); ++i) {
            if (currentIds[i] != devices[i].id) {
                changed = true;
                break;
            }
        }
    }
    if (!changed) return true;

    for (auto& device : devices) {
        if (device.handle) SDL_CloseGamepad(device.handle);
    }
    devices.clear();

    for (const SDL_JoystickID id : currentIds) {
        GamepadDevice device;
        device.id = id;
        device.handle = SDL_OpenGamepad(id);
        if (!device.handle) {
            error = std::string("SDL_OpenGamepad failed: ") + SDL_GetError();
            continue;
        }
        const char* name = SDL_GetGamepadName(device.handle);
        device.name = name ? name : "(unnamed)";
        device.type = SDL_GetGamepadType(device.handle);
        devices.push_back(std::move(device));
    }
    error.clear();
    return true;
}

bool refreshJoysticks(std::vector<JoystickInfo>& joysticks, std::string& error) {
    int count = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&count);
    if (!ids && count > 0) {
        error = std::string("SDL_GetJoysticks failed: ") + SDL_GetError();
        return false;
    }

    std::vector<JoystickInfo> current;
    if (ids) {
        current.reserve(static_cast<size_t>(count));
        for (int index = 0; index < count; ++index) {
            const SDL_JoystickID id = ids[index];
            JoystickInfo info;
            info.id = id;
            const char* name = SDL_GetJoystickNameForID(id);
            info.name = name ? name : "(unnamed)";
            const char* gamepadName = SDL_GetGamepadNameForID(id);
            info.gamepadName = gamepadName ? gamepadName : "not mapped as SDL gamepad";
            info.type = SDL_GetGamepadTypeForID(id);
            info.vendor = SDL_GetJoystickVendorForID(id);
            info.product = SDL_GetJoystickProductForID(id);
            current.push_back(std::move(info));
        }
        SDL_free(ids);
    }
    joysticks = std::move(current);
    error.clear();
    return true;
}

std::vector<int> matchDeviceSlots(const std::vector<GamepadDevice>& devices,
                                  const win::InputManager& input) {
    std::vector<int> result(devices.size(), -1);
    std::unordered_set<int> usedSlots;
    const auto slots = input.getConnectedGamepadIds();
    for (size_t deviceIndex = 0; deviceIndex < devices.size(); ++deviceIndex) {
        for (const int slot : slots) {
            if (!usedSlots.count(slot) &&
                input.getGamepadName(static_cast<unsigned int>(slot)) ==
                    devices[deviceIndex].name) {
                result[deviceIndex] = slot;
                usedSlots.insert(slot);
                break;
            }
        }
    }
    return result;
}

void applyProfile(win::InputManager& input, unsigned int slot, int profile) {
    win::GamepadMapping mapping;
    switch (profile) {
        case 0: mapping = input.getGenericMapping(); break;
        case 1: mapping = input.getXboxMapping(); break;
        case 2: mapping = input.getPlayStationMapping(); break;
        case 3: mapping = input.getNintendoMapping(); break;
        default:
            mapping = input.getGamepadMapping(slot);
            mapping.name = "Custom";
            mapping.gamepadId = "custom";
            break;
    }
    input.setGamepadMapping(slot, mapping);
}

const char* profileName(int profile) {
    switch (profile) {
        case 0: return "Generic";
        case 1: return "Xbox";
        case 2: return "PlayStation";
        case 3: return "Nintendo";
        default: return "Custom (keep current)";
    }
}

std::array<std::string, SDL_GAMEPAD_BUTTON_COUNT> makeButtonNames() {
    std::array<std::string, SDL_GAMEPAD_BUTTON_COUNT> names;
    for (int index = 0; index < SDL_GAMEPAD_BUTTON_COUNT; ++index) {
        names[static_cast<size_t>(index)] =
            buttonName(static_cast<SDL_GamepadButton>(index));
    }
    return names;
}

struct TesterUi {
    int selectedSlot = 0;
    int selectedAction = 0;
    int selectedButton = SDL_GAMEPAD_BUTTON_SOUTH;
    std::array<char, 96> actionName{};
    std::array<char, 512> mappingPath{};
    std::string status;

    TesterUi() {
        std::snprintf(mappingPath.data(), mappingPath.size(),
                      "%s", "WinEngineGamepadMappings.ini");
    }
};

void renderSdlPanel(const GamepadDevice* device) {
    ImGui::TextWrapped(
        "SDL hardware mapping: SDL_Gamepad exposes controls after SDL's gamepad "
        "mapping database. These are not raw HID button/axis indices.");
    ImGui::Separator();
    if (!device || !device->handle) {
        ImGui::TextDisabled("No SDL gamepad matched the selected InputManager slot.");
        return;
    }

    const char* type = SDL_GetGamepadStringForType(device->type);
    ImGui::Text("SDL ID %d | %s | type=%s", static_cast<int>(device->id),
                device->name.c_str(), type ? type : "unknown");

    ImGui::Text("SDL standardized axes (raw -> normalized):");
    for (const auto& axis : SDL_AXES) {
        const Sint16 raw = SDL_GetGamepadAxis(device->handle, axis.axis);
        ImGui::Text("%-8s raw %6d  ->  %+.3f", axis.name,
                    static_cast<int>(raw), normalizedAxis(raw, axis.trigger));
    }

    ImGui::Spacing();
    ImGui::Text("SDL standardized buttons:");
    if (ImGui::BeginTable("sdl-buttons", 3, ImGuiTableFlags_BordersInnerV)) {
        for (int index = 0; index < SDL_GAMEPAD_BUTTON_COUNT; ++index) {
            ImGui::TableNextColumn();
            const auto button = static_cast<SDL_GamepadButton>(index);
            const bool pressed = SDL_GetGamepadButton(device->handle, button);
            if (pressed) {
                ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.45f, 1.f),
                                   "%s [%d] pressed", buttonName(button).c_str(), index);
            } else {
                ImGui::TextDisabled("%s [%d]", buttonName(button).c_str(), index);
            }
        }
        ImGui::EndTable();
    }
}

void renderInputManagerPanel(win::InputManager& input, unsigned int slot) {
    ImGui::Text("InputManager profile output");
    if (!input.isGamepadConnected(slot)) {
        ImGui::TextDisabled("Selected slot is disconnected; profile settings can still be edited.");
        return;
    }

    ImGui::Text("Slot %u | %s", slot, input.getGamepadName(slot).c_str());
    ImGui::TextWrapped(
        "Logical axes after this slot's profile (sticks/D-pad: -100..100; triggers: 0..100):");
    ImGui::Text("LeftX %+.1f   LeftY %+.1f", input.getLeftX(slot), input.getLeftY(slot));
    ImGui::Text("RightX %+.1f  RightY %+.1f", input.getRightX(slot), input.getRightY(slot));
    ImGui::Text("TriggerL %+.1f TriggerR %+.1f",
                input.getTriggerL(slot), input.getTriggerR(slot));
    ImGui::Text("DpadX %+.1f    DpadY %+.1f",
                input.getDpadX(slot), input.getDpadY(slot));
}

void renderProfileControls(win::InputManager& input, TesterUi& ui) {
    const unsigned int slot = static_cast<unsigned int>(ui.selectedSlot);
    win::GamepadMapping mapping = input.getGamepadMapping(slot);
    ImGui::Text("Profile for slot %u: %s", slot, mapping.name.c_str());

    if (ImGui::BeginCombo("Apply profile preset", mapping.name.c_str())) {
        for (int profile = 0; profile < 5; ++profile) {
            const bool selected = mapping.name == profileName(profile);
            if (ImGui::Selectable(profileName(profile), selected)) {
                applyProfile(input, slot, profile);
                ui.status = std::string("Applied ") + profileName(profile) +
                            " profile to slot " + std::to_string(slot) + ".";
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }

    ImGui::TextWrapped(
        "Each slot keeps its own profile. Presets only change InputManager's "
        "application-level actions/axes; they do not alter SDL's hardware mapping.");

    if (ImGui::CollapsingHeader("Profile axes: logical input -> SDL source")) {
        mapping = input.getGamepadMapping(slot);
        for (size_t target = 0; target < mapping.axes.size(); ++target) {
            ImGui::PushID(static_cast<int>(target));
            ImGui::Text("%s", AXIS_NAMES[target]);
            ImGui::SameLine();
            int source = static_cast<int>(mapping.axes[target].source);
            bool inverted = mapping.axes[target].inverted;
            ImGui::SetNextItemWidth(130.f);
            bool changed = ImGui::Combo("Source", &source, AXIS_NAMES.data(),
                                        static_cast<int>(AXIS_NAMES.size()));
            ImGui::SameLine();
            changed |= ImGui::Checkbox("Invert", &inverted);
            if (changed) {
                input.setGamepadAxisMapping(
                    slot, static_cast<win::GamepadAxis>(target),
                    static_cast<win::GamepadAxis>(source), inverted);
            }
            ImGui::PopID();
        }
    }

    if (ImGui::CollapsingHeader("Profile actions: action -> SDL button")) {
        mapping = input.getGamepadMapping(slot);
        std::vector<std::string> actionNames;
        actionNames.reserve(mapping.actions.size());
        for (const auto& action : mapping.actions) actionNames.push_back(action.first);
        std::sort(actionNames.begin(), actionNames.end());
        if (!actionNames.empty()) {
            ui.selectedAction = std::clamp(
                ui.selectedAction, 0, static_cast<int>(actionNames.size()) - 1);
            std::vector<const char*> actionLabels;
            actionLabels.reserve(actionNames.size());
            for (const auto& name : actionNames) actionLabels.push_back(name.c_str());
            if (ImGui::Combo("Existing action", &ui.selectedAction,
                             actionLabels.data(), static_cast<int>(actionLabels.size()))) {
                const auto& selectedName = actionNames[static_cast<size_t>(ui.selectedAction)];
                std::snprintf(ui.actionName.data(), ui.actionName.size(), "%s",
                              selectedName.c_str());
                ui.selectedButton = static_cast<int>(mapping.actions.at(selectedName));
            }
        }

        ImGui::InputText("Action name", ui.actionName.data(), ui.actionName.size());
        static const auto buttonNames = makeButtonNames();
        std::vector<const char*> buttonLabels;
        buttonLabels.reserve(buttonNames.size());
        for (const auto& name : buttonNames) buttonLabels.push_back(name.c_str());
        ui.selectedButton = std::clamp(
            ui.selectedButton, 0, static_cast<int>(buttonLabels.size()) - 1);
        ImGui::Combo("SDL standardized button", &ui.selectedButton,
                     buttonLabels.data(), static_cast<int>(buttonLabels.size()));
        if (ImGui::Button("Assign button to action")) {
            if (ui.actionName[0] == '\0') {
                ui.status = "Enter an action name before assigning a button.";
            } else {
                input.bindGamepadAction(
                    slot, ui.actionName.data(),
                    static_cast<unsigned int>(ui.selectedButton));
                ui.status = "Updated profile action '" +
                            std::string(ui.actionName.data()) + "'.";
            }
        }

        mapping = input.getGamepadMapping(slot);
        if (ImGui::BeginTable("profile-actions", 3, ImGuiTableFlags_Borders |
                                                        ImGuiTableFlags_RowBg)) {
            ImGui::TableSetupColumn("Action");
            ImGui::TableSetupColumn("Button");
            ImGui::TableSetupColumn("State");
            ImGui::TableHeadersRow();
            for (const auto& action : mapping.actions) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(action.first.c_str());
                ImGui::TableNextColumn();
                const int button = static_cast<int>(action.second);
                ImGui::Text("%s [%d]",
                            buttonName(static_cast<SDL_GamepadButton>(button)).c_str(),
                            button);
                ImGui::TableNextColumn();
                if (input.isGamepadActionHeld(action.first, slot)) {
                    ImGui::TextColored(ImVec4(0.35f, 0.95f, 0.45f, 1.f), "held");
                } else {
                    ImGui::TextDisabled("released");
                }
            }
            ImGui::EndTable();
        }
    }

    ImGui::Separator();
    ImGui::InputText("Profile INI file", ui.mappingPath.data(), ui.mappingPath.size());
    if (ImGui::Button("Save all slot profiles")) {
        if (ui.mappingPath[0] == '\0') {
            ui.status = "Enter a profile INI path before saving.";
        } else if (input.saveGamepadMappings(ui.mappingPath.data())) {
            ui.status = std::string("Saved slot profiles to ") + ui.mappingPath.data();
        } else {
            ui.status = std::string("Could not save profiles to ") + ui.mappingPath.data();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Load slot profiles")) {
        if (ui.mappingPath[0] == '\0') {
            ui.status = "Enter a profile INI path before loading.";
        } else if (input.loadGamepadMappings(ui.mappingPath.data())) {
            ui.status = std::string("Loaded slot profiles from ") + ui.mappingPath.data();
        } else {
            ui.status = std::string("Could not load profiles from ") + ui.mappingPath.data();
        }
    }
}

void renderJoystickList(const std::vector<JoystickInfo>& joysticks) {
    if (!ImGui::CollapsingHeader("SDL joystick enumeration (raw device discovery)")) return;
    if (joysticks.empty()) {
        ImGui::TextDisabled("No SDL joystick devices found.");
        return;
    }
    for (const auto& joystick : joysticks) {
        const char* type = SDL_GetGamepadStringForType(joystick.type);
        ImGui::Text("SDL ID %d | %s | vendor %04X product %04X | gamepad=%s | type=%s",
                    static_cast<int>(joystick.id), joystick.name.c_str(),
                    joystick.vendor, joystick.product, joystick.gamepadName.c_str(),
                    type ? type : "unknown");
    }
}

void renderUi(const std::vector<GamepadDevice>& devices,
              const std::vector<JoystickInfo>& joysticks,
              win::InputManager& input,
              TesterUi& ui,
              const std::string& refreshError) {
    ImGui::SetNextWindowSize(ImVec2(1150.f, 850.f), ImGuiCond_FirstUseEver);
    ImGui::Begin("WinEngine Gamepad Tester");
    ImGui::TextWrapped(
        "SDL hardware mapping is owned by SDL's mapping database. The selected "
        "InputManager profile is a separate application-level mapping.");
    ImGui::Text("SDL gamepads: %d | InputManager connected slots: %d",
                static_cast<int>(devices.size()), input.getConnectedGamepadsCount());
    if (!refreshError.empty()) {
        ImGui::TextColored(ImVec4(1.f, 0.35f, 0.3f, 1.f), "%s", refreshError.c_str());
    }

    std::array<std::string, 8> slotNames;
    std::array<const char*, 8> slotLabels{};
    for (size_t slot = 0; slot < slotNames.size(); ++slot) {
        const bool connected = input.isGamepadConnected(static_cast<unsigned int>(slot));
        slotNames[slot] = "Slot " + std::to_string(slot) +
            (connected ? " - " + input.getGamepadName(static_cast<unsigned int>(slot))
                       : " - disconnected");
        slotLabels[slot] = slotNames[slot].c_str();
    }
    ui.selectedSlot = std::clamp(ui.selectedSlot, 0, 7);
    ImGui::Combo("InputManager slot", &ui.selectedSlot,
                 slotLabels.data(), static_cast<int>(slotLabels.size()));

    const auto deviceSlots = matchDeviceSlots(devices, input);
    const GamepadDevice* selectedDevice = nullptr;
    for (size_t index = 0; index < devices.size(); ++index) {
        if (deviceSlots[index] == ui.selectedSlot) {
            selectedDevice = &devices[index];
            break;
        }
    }

    if (ImGui::BeginTable("comparison", 2, ImGuiTableFlags_BordersInnerV)) {
        ImGui::TableSetupColumn("SDL hardware mapping (SDL_Gamepad)");
        ImGui::TableSetupColumn("InputManager profile output");
        ImGui::TableHeadersRow();
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        renderSdlPanel(selectedDevice);
        ImGui::TableNextColumn();
        renderInputManagerPanel(input, static_cast<unsigned int>(ui.selectedSlot));
        ImGui::EndTable();
    }

    ImGui::Spacing();
    renderProfileControls(input, ui);

    ImGui::Separator();
    ImGui::TextWrapped("Rumble is never automatic; it runs only when requested below.");
    if (ImGui::Button("Send rumble to selected slot (600 ms)")) {
        const auto slot = static_cast<unsigned int>(ui.selectedSlot);
        if (!input.isGamepadConnected(slot)) {
            ui.status = "Rumble not sent: selected InputManager slot is disconnected.";
        } else if (input.rumbleGamepad(slot, 0xFFFF, 0xFFFF, 600)) {
            ui.status = "Rumble requested for slot " + std::to_string(slot) + ".";
        } else {
            ui.status = "SDL rejected rumble for the selected slot.";
        }
    }
    renderJoystickList(joysticks);
    if (!ui.status.empty()) {
        ImGui::Separator();
        ImGui::TextWrapped("%s", ui.status.c_str());
    }
    ImGui::End();
}

void closeGamepads(std::vector<GamepadDevice>& devices) {
    for (auto& device : devices) {
        if (device.handle) {
            SDL_CloseGamepad(device.handle);
            device.handle = nullptr;
        }
    }
    devices.clear();
}

} // namespace

int main() {
    // Set this before SDL initialization to expose older DirectInput devices.
    if (!SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, "1")) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                    "Could not enable DirectInput discovery: %s", SDL_GetError());
    }
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                     "SDL gamepad subsystem failed to initialize: %s", SDL_GetError());
        return 1;
    }

    {
        win::InputManager input;
        sf::RenderWindow window(sf::VideoMode({1280, 900}),
                                "WinEngine Gamepad Tester");
        window.setFramerateLimit(60);
        if (!ImGui::SFML::Init(window)) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Could not initialize ImGui-SFML.");
            return 1;
        }

        std::vector<GamepadDevice> devices;
        std::vector<JoystickInfo> joysticks;
        TesterUi ui;
        std::string refreshError;
        (void)refreshGamepads(devices, refreshError);
        (void)refreshJoysticks(joysticks, refreshError);

        sf::Clock deltaClock;
        auto nextRefresh = std::chrono::steady_clock::now();
        while (window.isOpen()) {
            while (const auto event = window.pollEvent()) {
                ImGui::SFML::ProcessEvent(window, *event);
                if (event->is<sf::Event::Closed>()) {
                    window.close();
                } else if (const auto* key = event->getIf<sf::Event::KeyPressed>();
                           key && key->code == sf::Keyboard::Key::Escape) {
                    window.close();
                }
            }

            const sf::Time dt = deltaClock.restart();
            input.update(std::clamp(dt.asSeconds(), 0.f, 0.25f));
            const auto now = std::chrono::steady_clock::now();
            if (now >= nextRefresh) {
                (void)refreshGamepads(devices, refreshError);
                std::string joystickError;
                if (!refreshJoysticks(joysticks, joystickError)) {
                    refreshError = std::move(joystickError);
                }
                nextRefresh = now + std::chrono::milliseconds(400);
            }

            ImGui::SFML::Update(window, dt);
            renderUi(devices, joysticks, input, ui, refreshError);
            window.clear(sf::Color(24, 28, 35));
            ImGui::SFML::Render(window);
            window.display();
        }

        ImGui::SFML::Shutdown();
        closeGamepads(devices);
    }
    return 0;
}
