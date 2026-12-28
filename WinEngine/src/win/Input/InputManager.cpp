// win/Input/InputManager.cpp - VERSION COMPLÈTE CORRIGÉE (SDL3 Gamepads + SFML 3)
#include <win/Input/InputManager.hpp>
#include <win/Utils/Logger.hpp>
#include <SDL3/SDL.h>
#include <win/Input/GameControllerMapping.hpp> // contient GAME_CONTROLLER_DB
#include <cmath>
#include <algorithm>
#include <random>
#include <chrono>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <sstream>
#include <filesystem>
#include <charconv>
#include <cctype>

namespace win {

namespace {

bool loadIniForUpdate(const std::string& filePath, CSimpleIniA& ini) {
    std::error_code error;
    const bool exists = std::filesystem::exists(filePath, error);
    if (error) {
        WIN_LOG_ERROR("Failed to inspect INI file: " + filePath);
        return false;
    }
    if (!exists) return true;
    if (ini.LoadFile(filePath.c_str()) < 0) {
        WIN_LOG_ERROR("Failed to load INI file before updating: " + filePath);
        return false;
    }
    return true;
}

void clearIniSectionsWithPrefix(CSimpleIniA& ini, const std::string& prefix) {
    CSimpleIniA::TNamesDepend sections;
    ini.GetAllSections(sections);
    for (const auto& section : sections) {
        const std::string name = section.pItem;
        if (name.compare(0, prefix.size(), prefix) == 0) {
            ini.Delete(section.pItem, nullptr, true);
        }
    }
}

void writeDirectionBinding(CSimpleIniA& ini, const DirectionBinding& binding) {
    ini.SetLongValue("Direction", "gamepadId", binding.gamepadId);
    ini.SetBoolValue("Direction", "useKeyboard", binding.useKeyboard);
    ini.SetBoolValue("Direction", "useGamepad", binding.useGamepad);
    ini.SetBoolValue("Direction", "useDpad", binding.useDpad);
    ini.SetBoolValue("Direction", "useLeftStick", binding.useLeftStick);
    static const char* names[] = {"up", "down", "left", "right"};
    for (size_t i = 0; i < binding.keyboardKeys.size(); ++i) {
        ini.SetLongValue("Direction", names[i],
                         static_cast<int>(binding.keyboardKeys[i]));
    }
}

bool readDirectionBinding(CSimpleIniA& ini, DirectionBinding& binding) {
    if (!ini.GetValue("Direction", "gamepadId", nullptr) &&
        !ini.GetValue("Direction", "useKeyboard", nullptr) &&
        !ini.GetValue("Direction", "useGamepad", nullptr) &&
        !ini.GetValue("Direction", "useDpad", nullptr) &&
        !ini.GetValue("Direction", "useLeftStick", nullptr) &&
        !ini.GetValue("Direction", "up", nullptr) &&
        !ini.GetValue("Direction", "down", nullptr) &&
        !ini.GetValue("Direction", "left", nullptr) &&
        !ini.GetValue("Direction", "right", nullptr)) {
        return false;
    }
    binding.gamepadId = static_cast<unsigned int>(
        ini.GetLongValue("Direction", "gamepadId", binding.gamepadId));
    binding.useKeyboard = ini.GetBoolValue("Direction", "useKeyboard", binding.useKeyboard);
    binding.useGamepad = ini.GetBoolValue("Direction", "useGamepad", binding.useGamepad);
    binding.useDpad = ini.GetBoolValue("Direction", "useDpad", binding.useDpad);
    binding.useLeftStick = ini.GetBoolValue("Direction", "useLeftStick", binding.useLeftStick);
    static const char* names[] = {"up", "down", "left", "right"};
    for (size_t i = 0; i < binding.keyboardKeys.size(); ++i) {
        binding.keyboardKeys[i] = static_cast<sf::Keyboard::Key>(
            ini.GetLongValue("Direction", names[i],
                             static_cast<int>(binding.keyboardKeys[i])));
    }
    return true;
}

bool parseUnsignedId(const std::string& value, unsigned int& id) {
    if (value.empty()) return false;
    const char* begin = value.data();
    const char* end = begin + value.size();
    const auto result = std::from_chars(begin, end, id);
    return result.ec == std::errc{} && result.ptr == end;
}

size_t utf8CodepointCount(const std::string& text) {
    size_t count = 0;
    for (unsigned char byte : text) {
        if ((byte & 0xC0) != 0x80) ++count;
    }
    return count;
}

size_t utf8PrefixLength(const std::string& text, size_t maxCodepoints) {
    size_t count = 0;
    size_t index = 0;
    while (index < text.size() && count < maxCodepoints) {
        const unsigned char lead = static_cast<unsigned char>(text[index]);
        size_t length = 1;
        if ((lead & 0xE0) == 0xC0) length = 2;
        else if ((lead & 0xF0) == 0xE0) length = 3;
        else if ((lead & 0xF8) == 0xF0) length = 4;
        if (index + length > text.size()) length = 1;
        for (size_t i = 1; i < length; ++i) {
            if ((static_cast<unsigned char>(text[index + i]) & 0xC0) != 0x80) {
                length = 1;
                break;
            }
        }
        index += length;
        ++count;
    }
    return index;
}

sf::Vector2f applyRadialDeadzone(float x, float y, float deadzone) {
    const float magnitude = std::sqrt(x * x + y * y);
    if (magnitude <= deadzone) return {0.f, 0.f};
    const float scaledMagnitude = std::min(1.f, (magnitude - deadzone) / (100.f - deadzone));
    return {x / magnitude * scaledMagnitude, y / magnitude * scaledMagnitude};
}

} // namespace

// =========================================================
// SERIALIZATION JSON & INI
// =========================================================

nlohmann::json TimedInput::toJson() const {
    nlohmann::json j;
    j["key"] = static_cast<int>(key);
    j["mouseButton"] = static_cast<int>(mouseButton);
    j["mouseWheel"] = static_cast<int>(mouseWheel);
    j["gamepadButton"] = gamepadButton;
    j["gamepadId"] = gamepadId;
    j["gamepadAxis"] = static_cast<int>(gamepadAxis);
    j["axisValue"] = axisValue;
    j["wheelDelta"] = wheelDelta;
    j["direction"] = static_cast<int>(direction);
    j["timestamp"] = timestamp;
    j["seqId"] = std::to_string(seqId);
    j["isKeyboard"] = isKeyboard;
    j["isMouse"] = isMouse;
    j["isMouseWheel"] = isMouseWheel;
    j["isGamepad"] = isGamepad;
    j["isGamepadAxis"] = isGamepadAxis;
    j["isDirection"] = isDirection;
    j["isPressed"] = isPressed;
    return j;
}

TimedInput TimedInput::fromJson(const nlohmann::json& j) {
    TimedInput ti;
    ti.key = static_cast<sf::Keyboard::Key>(j.value("key", static_cast<int>(sf::Keyboard::Key::Unknown)));
    ti.mouseButton = static_cast<sf::Mouse::Button>(j.value("mouseButton", 0));
    ti.mouseWheel = static_cast<sf::Mouse::Wheel>(j.value("mouseWheel", 0));
    ti.gamepadButton = j.value("gamepadButton", 0u);
    ti.gamepadId = j.value("gamepadId", 0);
    ti.gamepadAxis = static_cast<GamepadAxis>(j.value("gamepadAxis", 0));
    ti.axisValue = j.value("axisValue", 0.f);
    ti.wheelDelta = j.value("wheelDelta", 0.f);
    ti.direction = static_cast<Direction8Way>(j.value("direction", 0));
    ti.timestamp = j.value("timestamp", 0.f);
    ti.seqId = std::strtoull(j.value("seqId", std::string("0")).c_str(), nullptr, 10);
    ti.isKeyboard = j.value("isKeyboard", false);
    ti.isMouse = j.value("isMouse", false);
    ti.isMouseWheel = j.value("isMouseWheel", false);
    ti.isGamepad = j.value("isGamepad", false);
    ti.isGamepadAxis = j.value("isGamepadAxis", false);
    ti.isDirection = j.value("isDirection", false);
    ti.isPressed = j.value("isPressed", false);
    return ti;
}

void TimedInput::toIni(CSimpleIniA& ini, const std::string& section, int index) const {
    const std::string s = section + "_input_" + std::to_string(index);
    ini.SetLongValue(s.c_str(), "key", static_cast<long>(key));
    ini.SetLongValue(s.c_str(), "mouseButton", static_cast<long>(mouseButton));
    ini.SetLongValue(s.c_str(), "mouseWheel", static_cast<long>(mouseWheel));
    ini.SetLongValue(s.c_str(), "gamepadButton", static_cast<long>(gamepadButton));
    ini.SetLongValue(s.c_str(), "gamepadId", static_cast<long>(gamepadId));
    ini.SetLongValue(s.c_str(), "gamepadAxis", static_cast<long>(gamepadAxis));
    ini.SetDoubleValue(s.c_str(), "axisValue", axisValue);
    ini.SetDoubleValue(s.c_str(), "wheelDelta", wheelDelta);
    ini.SetLongValue(s.c_str(), "direction", static_cast<long>(direction));
    ini.SetDoubleValue(s.c_str(), "timestamp", timestamp);
    ini.SetValue(s.c_str(), "seqId", std::to_string(seqId).c_str());   // uint64 : en texte (long = 32 bits sous Windows)
    ini.SetBoolValue(s.c_str(), "isKeyboard", isKeyboard);
    ini.SetBoolValue(s.c_str(), "isMouse", isMouse);
    ini.SetBoolValue(s.c_str(), "isMouseWheel", isMouseWheel);
    ini.SetBoolValue(s.c_str(), "isGamepad", isGamepad);
    ini.SetBoolValue(s.c_str(), "isGamepadAxis", isGamepadAxis);
    ini.SetBoolValue(s.c_str(), "isDirection", isDirection);
    ini.SetBoolValue(s.c_str(), "isPressed", isPressed);
}

TimedInput TimedInput::fromIni(CSimpleIniA& ini, const std::string& section, int index) {
    const std::string s = section + "_input_" + std::to_string(index);
    TimedInput ti;
    ti.key = static_cast<sf::Keyboard::Key>(ini.GetLongValue(s.c_str(), "key", static_cast<long>(sf::Keyboard::Key::Unknown)));
    ti.mouseButton = static_cast<sf::Mouse::Button>(ini.GetLongValue(s.c_str(), "mouseButton", 0));
    ti.mouseWheel = static_cast<sf::Mouse::Wheel>(ini.GetLongValue(s.c_str(), "mouseWheel", 0));
    ti.gamepadButton = static_cast<unsigned int>(ini.GetLongValue(s.c_str(), "gamepadButton", 0));
    ti.gamepadId = static_cast<int>(ini.GetLongValue(s.c_str(), "gamepadId", 0));
    ti.gamepadAxis = static_cast<GamepadAxis>(ini.GetLongValue(s.c_str(), "gamepadAxis", 0));
    ti.axisValue = static_cast<float>(ini.GetDoubleValue(s.c_str(), "axisValue", 0.0));
    ti.wheelDelta = static_cast<float>(ini.GetDoubleValue(s.c_str(), "wheelDelta", 0.0));
    ti.direction = static_cast<Direction8Way>(ini.GetLongValue(s.c_str(), "direction", 0));
    ti.timestamp = static_cast<float>(ini.GetDoubleValue(s.c_str(), "timestamp", 0.0));
    ti.seqId = std::strtoull(ini.GetValue(s.c_str(), "seqId", "0"), nullptr, 10);
    ti.isKeyboard = ini.GetBoolValue(s.c_str(), "isKeyboard", false);
    ti.isMouse = ini.GetBoolValue(s.c_str(), "isMouse", false);
    ti.isMouseWheel = ini.GetBoolValue(s.c_str(), "isMouseWheel", false);
    ti.isGamepad = ini.GetBoolValue(s.c_str(), "isGamepad", false);
    ti.isGamepadAxis = ini.GetBoolValue(s.c_str(), "isGamepadAxis", false);
    ti.isDirection = ini.GetBoolValue(s.c_str(), "isDirection", false);
    ti.isPressed = ini.GetBoolValue(s.c_str(), "isPressed", false);
    return ti;
}

nlohmann::json InputEvent::toJson() const {
    nlohmann::json j;
    j["type"] = static_cast<int>(type);
    j["code"] = code;
    j["gamepadId"] = gamepadId;
    j["timestamp"] = timestamp;
    j["value"] = value;
    return j;
}

InputEvent InputEvent::fromJson(const nlohmann::json& j) {
    InputEvent ev;
    ev.type = static_cast<InputEvent::Type>(j.value("type", 0));
    ev.code = j.value("code", 0);
    ev.gamepadId = j.value("gamepadId", 0);
    ev.timestamp = j.value("timestamp", 0.f);
    ev.value = j.value("value", 0.f);
    return ev;
}

void InputEvent::toIni(CSimpleIniA& ini, const std::string& section, int index) const {
    const std::string s = section + "_event_" + std::to_string(index);
    ini.SetLongValue(s.c_str(), "type", static_cast<long>(type));
    ini.SetLongValue(s.c_str(), "code", static_cast<long>(code));
    ini.SetLongValue(s.c_str(), "gamepadId", static_cast<long>(gamepadId));
    ini.SetDoubleValue(s.c_str(), "timestamp", timestamp);
    ini.SetDoubleValue(s.c_str(), "value", value);
}

InputEvent InputEvent::fromIni(CSimpleIniA& ini, const std::string& section, int index) {
    const std::string s = section + "_event_" + std::to_string(index);
    InputEvent ev;
    ev.type = static_cast<InputEvent::Type>(ini.GetLongValue(s.c_str(), "type", 0));
    ev.code = static_cast<int>(ini.GetLongValue(s.c_str(), "code", 0));
    ev.gamepadId = static_cast<int>(ini.GetLongValue(s.c_str(), "gamepadId", 0));
    ev.timestamp = static_cast<float>(ini.GetDoubleValue(s.c_str(), "timestamp", 0.0));
    ev.value = static_cast<float>(ini.GetDoubleValue(s.c_str(), "value", 0.0));
    return ev;
}

std::string ComboElement::toString() const {
    switch (type) {
        case Type::Key:
            return "Key(" + std::to_string(static_cast<int>(key)) + ")";
        case Type::Direction:
            return "Dir(" + std::to_string(static_cast<int>(direction)) + ")";
        case Type::AnyKey:
            return "AnyKey";
        case Type::AnyDirection:
            return "AnyDir";
        case Type::Hold:
            return "Hold(" + std::to_string(static_cast<int>(key)) + "," + std::to_string(holdTime) + "s)";
        case Type::Release:
            return "Release(" + std::to_string(static_cast<int>(key)) + ")";
        case Type::MouseButton:
            return "MouseButton(" + std::to_string(static_cast<int>(mouseButton)) + ")";
        case Type::GamepadButton:
            return "GamepadButton(" + std::to_string(gamepadId) + "," +
                   std::to_string(gamepadButton) + ")";
        case Type::MouseWheel:
            return "MouseWheel(" + std::to_string(static_cast<int>(mouseWheel)) + "," +
                   std::to_string(wheelSign) + ")";
        default:
            return "Unknown";
    }
}

nlohmann::json ComboElement::toJson() const {
    nlohmann::json ej;
    ej["type"] = static_cast<int>(type);
    ej["key"] = static_cast<int>(key);
    ej["mouseButton"] = static_cast<int>(mouseButton);
    ej["mouseWheel"] = static_cast<int>(mouseWheel);
    ej["gamepadButton"] = gamepadButton;
    ej["gamepadId"] = gamepadId;
    ej["wheelSign"] = wheelSign;
    ej["direction"] = static_cast<int>(direction);
    ej["maxTime"] = maxTime;
    ej["holdTime"] = holdTime;
    ej["optional"] = optional;
    return ej;
}

ComboElement ComboElement::fromJson(const nlohmann::json& j) {
    ComboElement elem;
    elem.type = static_cast<ComboElement::Type>(j.value("type", 0));
    elem.key = static_cast<sf::Keyboard::Key>(j.value("key", static_cast<int>(sf::Keyboard::Key::Unknown)));
    elem.mouseButton = static_cast<sf::Mouse::Button>(j.value("mouseButton", 0));
    elem.mouseWheel = static_cast<sf::Mouse::Wheel>(j.value("mouseWheel", 0));
    elem.gamepadButton = j.value("gamepadButton", 0u);
    elem.gamepadId = j.value("gamepadId", 0);
    elem.wheelSign = j.value("wheelSign", 1) < 0 ? -1 : 1;
    elem.direction = static_cast<Direction8Way>(j.value("direction", 0));
    elem.maxTime = j.value("maxTime", 0.3f);
    elem.holdTime = j.value("holdTime", 0.f);
    elem.optional = j.value("optional", false);
    return elem;
}

void ComboElement::toIni(CSimpleIniA& ini, const std::string& section, int index) const {
    std::string elemSection = section + "_elem_" + std::to_string(index);
    ini.SetLongValue(elemSection.c_str(), "type", static_cast<int>(type));
    ini.SetLongValue(elemSection.c_str(), "key", static_cast<int>(key));
    ini.SetLongValue(elemSection.c_str(), "mouseButton", static_cast<int>(mouseButton));
    ini.SetLongValue(elemSection.c_str(), "mouseWheel", static_cast<int>(mouseWheel));
    ini.SetLongValue(elemSection.c_str(), "gamepadButton", static_cast<long>(gamepadButton));
    ini.SetLongValue(elemSection.c_str(), "gamepadId", gamepadId);
    ini.SetLongValue(elemSection.c_str(), "wheelSign", wheelSign);
    ini.SetLongValue(elemSection.c_str(), "direction", static_cast<int>(direction));
    ini.SetDoubleValue(elemSection.c_str(), "maxTime", maxTime);
    ini.SetDoubleValue(elemSection.c_str(), "holdTime", holdTime);
    ini.SetBoolValue(elemSection.c_str(), "optional", optional);
}

ComboElement ComboElement::fromIni(CSimpleIniA& ini, const std::string& section, int index) {
    std::string elemSection = section + "_elem_" + std::to_string(index);
    ComboElement elem;
    elem.type = static_cast<ComboElement::Type>(ini.GetLongValue(elemSection.c_str(), "type", 0));
    elem.key = static_cast<sf::Keyboard::Key>(ini.GetLongValue(elemSection.c_str(), "key", static_cast<int>(sf::Keyboard::Key::Unknown)));
    elem.mouseButton = static_cast<sf::Mouse::Button>(ini.GetLongValue(elemSection.c_str(), "mouseButton", 0));
    elem.mouseWheel = static_cast<sf::Mouse::Wheel>(ini.GetLongValue(elemSection.c_str(), "mouseWheel", 0));
    elem.gamepadButton = static_cast<unsigned int>(ini.GetLongValue(elemSection.c_str(), "gamepadButton", 0));
    elem.gamepadId = static_cast<int>(ini.GetLongValue(elemSection.c_str(), "gamepadId", 0));
    elem.wheelSign = ini.GetLongValue(elemSection.c_str(), "wheelSign", 1) < 0 ? -1 : 1;
    elem.direction = static_cast<Direction8Way>(ini.GetLongValue(elemSection.c_str(), "direction", 0));
    elem.maxTime = static_cast<float>(ini.GetDoubleValue(elemSection.c_str(), "maxTime", 0.3));
    elem.holdTime = static_cast<float>(ini.GetDoubleValue(elemSection.c_str(), "holdTime", 0.0));
    elem.optional = ini.GetBoolValue(elemSection.c_str(), "optional", false);
    return elem;
}

std::string Combo::getSequenceString() const {
    std::string out;
    for (size_t i = 0; i < sequence.size(); ++i) {
        if (i > 0) out += " -> ";
        out += sequence[i].toString();
    }
    return out;
}

nlohmann::json Combo::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["name"] = name;
    j["priority"] = priority;
    j["cancelable"] = cancelable;
    j["once"] = once;
    j["maxTotalTime"] = maxTotalTime;
    j["requiredTags"] = requiredTags;
    for (const auto& elem : sequence) {
        j["sequence"].push_back(elem.toJson());
    }
    return j;
}

Combo Combo::fromJson(const nlohmann::json& j) {
    Combo combo;
    combo.id = j.value("id", "");
    combo.name = j.value("name", "");
    combo.priority = j.value("priority", 0);
    combo.cancelable = j.value("cancelable", true);
    combo.once = j.value("once", true);
    combo.maxTotalTime = j.value("maxTotalTime", 1.f);
    if (j.contains("requiredTags")) {
        for (const auto& tag : j["requiredTags"]) {
            combo.requiredTags.push_back(tag.get<std::string>());
        }
    }
    if (j.contains("sequence")) {
        for (const auto& elemJson : j["sequence"]) {
            combo.sequence.push_back(ComboElement::fromJson(elemJson));
        }
    }
    return combo;
}

void Combo::toIni(CSimpleIniA& ini, const std::string& section) const {
    ini.SetValue(section.c_str(), "id", id.c_str());
    ini.SetValue(section.c_str(), "name", name.c_str());
    ini.SetLongValue(section.c_str(), "priority", static_cast<long>(priority));
    ini.SetBoolValue(section.c_str(), "cancelable", cancelable);
    ini.SetBoolValue(section.c_str(), "once", once);
    ini.SetDoubleValue(section.c_str(), "maxTotalTime", maxTotalTime);
    ini.SetLongValue(section.c_str(), "tagCount", static_cast<long>(requiredTags.size()));
    for (size_t i = 0; i < requiredTags.size(); ++i) {
        ini.SetValue(section.c_str(), ("tag_" + std::to_string(i)).c_str(), requiredTags[i].c_str());
    }
    ini.SetLongValue(section.c_str(), "elementCount", static_cast<long>(sequence.size()));
    for (size_t i = 0; i < sequence.size(); ++i) {
        sequence[i].toIni(ini, section, static_cast<int>(i));
    }
}

Combo Combo::fromIni(CSimpleIniA& ini, const std::string& section) {
    Combo combo;
    combo.id = ini.GetValue(section.c_str(), "id", "");
    combo.name = ini.GetValue(section.c_str(), "name", "");
    combo.priority = static_cast<int>(ini.GetLongValue(section.c_str(), "priority", 0));
    combo.cancelable = ini.GetBoolValue(section.c_str(), "cancelable", true);
    combo.once = ini.GetBoolValue(section.c_str(), "once", true);
    combo.maxTotalTime = static_cast<float>(ini.GetDoubleValue(section.c_str(), "maxTotalTime", 1.0));
    const long tagCount = ini.GetLongValue(section.c_str(), "tagCount", 0);
    for (long i = 0; i < tagCount; ++i) {
        combo.requiredTags.push_back(ini.GetValue(section.c_str(), ("tag_" + std::to_string(i)).c_str(), ""));
    }
    const long elementCount = ini.GetLongValue(section.c_str(), "elementCount", 0);
    for (long i = 0; i < elementCount; ++i) {
        combo.sequence.push_back(ComboElement::fromIni(ini, section, static_cast<int>(i)));
    }
    return combo;
}

nlohmann::json ReplayFrame::toJson() const {
    nlohmann::json j;
    j["frameNumber"] = frameNumber;
    j["deltaTime"] = deltaTime;
    j["randomSeed"] = randomSeed;
    for (const auto& input : inputs) {
        j["inputs"].push_back(input.toJson());
    }
    for (const auto& event : events) {
        j["events"].push_back(event.toJson());
    }
    return j;
}

ReplayFrame ReplayFrame::fromJson(const nlohmann::json& j) {
    ReplayFrame frame;
    frame.frameNumber = j.value("frameNumber", 0u);
    frame.deltaTime = j.value("deltaTime", 0.f);
    frame.randomSeed = j.value("randomSeed", 0u);
    if (j.contains("inputs")) {
        for (const auto& input : j["inputs"]) {
            frame.inputs.push_back(TimedInput::fromJson(input));
        }
    }
    if (j.contains("events")) {
        for (const auto& event : j["events"]) {
            frame.events.push_back(InputEvent::fromJson(event));
        }
    }
    return frame;
}

void ReplayFrame::toIni(CSimpleIniA& ini, const std::string& section, int index) const {
    const std::string s = section + "_frame_" + std::to_string(index);
    ini.SetLongValue(s.c_str(), "frameNumber", static_cast<long>(frameNumber));
    ini.SetDoubleValue(s.c_str(), "deltaTime", deltaTime);
    ini.SetValue(s.c_str(), "randomSeed", std::to_string(randomSeed).c_str());
    ini.SetLongValue(s.c_str(), "inputCount", static_cast<long>(inputs.size()));
    ini.SetLongValue(s.c_str(), "eventCount", static_cast<long>(events.size()));
    for (size_t i = 0; i < inputs.size(); ++i) inputs[i].toIni(ini, s, static_cast<int>(i));
    for (size_t i = 0; i < events.size(); ++i) events[i].toIni(ini, s, static_cast<int>(i));
}

ReplayFrame ReplayFrame::fromIni(CSimpleIniA& ini, const std::string& section, int index) {
    const std::string s = section + "_frame_" + std::to_string(index);
    ReplayFrame frame;
    frame.frameNumber = static_cast<uint32_t>(std::strtoul(ini.GetValue(s.c_str(), "frameNumber", "0"), nullptr, 10));
    frame.deltaTime = static_cast<float>(ini.GetDoubleValue(s.c_str(), "deltaTime", 0.0));
    frame.randomSeed = static_cast<uint32_t>(std::strtoul(ini.GetValue(s.c_str(), "randomSeed", "0"), nullptr, 10));
    const long inputCount = ini.GetLongValue(s.c_str(), "inputCount", 0);
    const long eventCount = ini.GetLongValue(s.c_str(), "eventCount", 0);
    for (long i = 0; i < inputCount; ++i) frame.inputs.push_back(TimedInput::fromIni(ini, s, static_cast<int>(i)));
    for (long i = 0; i < eventCount; ++i) frame.events.push_back(InputEvent::fromIni(ini, s, static_cast<int>(i)));
    return frame;
}

nlohmann::json ReplayMetadata::toJson() const {
    nlohmann::json j;
    j["gameVersion"] = gameVersion;
    j["sceneName"] = sceneName;
    j["startTime"] = std::chrono::duration_cast<std::chrono::seconds>(startTime.time_since_epoch()).count();
    j["totalDuration"] = totalDuration;
    j["totalFrames"] = totalFrames;
    j["inputCount"] = inputCount;
    j["playerName"] = playerName;
    j["playerLevel"] = playerLevel;
    return j;
}

ReplayMetadata ReplayMetadata::fromJson(const nlohmann::json& j) {
    ReplayMetadata meta;
    meta.gameVersion = j.value("gameVersion", "");
    meta.sceneName = j.value("sceneName", "");
    auto startSec = j.value("startTime", 0LL);
    meta.startTime = std::chrono::system_clock::time_point(std::chrono::seconds(startSec));
    meta.totalDuration = j.value("totalDuration", 0.f);
    meta.totalFrames = j.value("totalFrames", 0u);
    meta.inputCount = j.value("inputCount", 0u);
    meta.playerName = j.value("playerName", "");
    meta.playerLevel = j.value("playerLevel", 1);
    return meta;
}

void ReplayMetadata::toIni(CSimpleIniA& ini, const std::string& section) const {
    ini.SetValue(section.c_str(), "gameVersion", gameVersion.c_str());
    ini.SetValue(section.c_str(), "sceneName", sceneName.c_str());
    const long long startSec = std::chrono::duration_cast<std::chrono::seconds>(startTime.time_since_epoch()).count();
    ini.SetValue(section.c_str(), "startTime", std::to_string(startSec).c_str());   // en texte (long = 32 bits sous Windows)
    ini.SetDoubleValue(section.c_str(), "totalDuration", totalDuration);
    ini.SetValue(section.c_str(), "totalFrames", std::to_string(totalFrames).c_str());
    ini.SetValue(section.c_str(), "inputCount", std::to_string(inputCount).c_str());
    ini.SetValue(section.c_str(), "playerName", playerName.c_str());
    ini.SetLongValue(section.c_str(), "playerLevel", static_cast<long>(playerLevel));
}

ReplayMetadata ReplayMetadata::fromIni(CSimpleIniA& ini, const std::string& section) {
    ReplayMetadata meta;
    meta.gameVersion = ini.GetValue(section.c_str(), "gameVersion", "");
    meta.sceneName = ini.GetValue(section.c_str(), "sceneName", "");
    const long long startSec = std::strtoll(ini.GetValue(section.c_str(), "startTime", "0"), nullptr, 10);
    meta.startTime = std::chrono::system_clock::time_point(std::chrono::seconds(startSec));
    meta.totalDuration = static_cast<float>(ini.GetDoubleValue(section.c_str(), "totalDuration", 0.0));
    meta.totalFrames = static_cast<uint32_t>(std::strtoul(ini.GetValue(section.c_str(), "totalFrames", "0"), nullptr, 10));
    meta.inputCount = static_cast<uint32_t>(std::strtoul(ini.GetValue(section.c_str(), "inputCount", "0"), nullptr, 10));
    meta.playerName = ini.GetValue(section.c_str(), "playerName", "");
    meta.playerLevel = static_cast<int>(ini.GetLongValue(section.c_str(), "playerLevel", 1));
    return meta;
}

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR (version SDL3)
// =========================================================

InputManager::InputManager() {
    m_currentTime = 0.f;
    m_mouseDelta = {0.f, 0.f};
    m_initialRandomSeed = static_cast<uint32_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    m_replayRng.seed(m_initialRandomSeed);

    // Evite le double-enumeration DirectInput/XInput sous Windows qui cause
    // des faux "connected -> disconnected -> reconnected" au demarrage.
    SDL_SetHint(SDL_HINT_JOYSTICK_DIRECTINPUT, "0");

    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        WIN_LOG_ERROR(std::string("SDL_Init(GAMEPAD) a echoue: ") + SDL_GetError());
    }

    // Charge la base de données de mapping depuis la constante embarquée
    std::stringstream dbStream(win::GAME_CONTROLLER_DB);
    std::string line;
    int added = 0;
    while (std::getline(dbStream, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (SDL_AddGamepadMapping(line.c_str()) >= 0) added++;
    }
    WIN_LOG_INFO("Controller database loaded: " + std::to_string(added) + " entries.");

    // Initialise les états des manettes
    for (unsigned int i = 0; i < 8; i++) {
        m_gamepads[i] = GamepadState{};
    }

    // Détecte les manettes déjà connectées au démarrage
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (ids) {
        for (int i = 0; i < count && i < 8; i++) {
            SDL_Gamepad* pad = SDL_OpenGamepad(ids[i]);
            if (!pad) continue;

            m_gamepads[i].connected = true;
            m_gamepads[i].sdlHandle = pad;
            m_gamepads[i].sdlId = ids[i];
            m_gamepads[i].name = SDL_GetGamepadName(pad) ? SDL_GetGamepadName(pad) : ("Gamepad " + std::to_string(i));

            SDL_GamepadType type = SDL_GetGamepadType(pad);
            m_gamepads[i].isPlayStation = (type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5);
            m_gamepads[i].isNintendo    = (type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO ||
                                           type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT ||
                                           type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT ||
                                           type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR);
            m_gamepads[i].isXbox        = (type == SDL_GAMEPAD_TYPE_XBOX360 || type == SDL_GAMEPAD_TYPE_XBOXONE);

            WIN_LOG_INFO("Gamepad detected at startup: " + m_gamepads[i].name + " (ID: " + std::to_string(i) + ")");
        }
        SDL_free(ids);
    }

    bindCommonShortcuts();

    WIN_LOG_INFO("InputManager created (SDL3 gamepads + SFML keyboard/mouse)");
}

InputManager::~InputManager() {
    for (unsigned int i = 0; i < 8; i++) {
        if (m_gamepads[i].sdlHandle) {
            SDL_CloseGamepad(m_gamepads[i].sdlHandle);
        }
    }
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    WIN_LOG_INFO("InputManager destroyed");
}

// =========================================================
// LECTURE CLAVIER/SOURIS
// =========================================================

void InputManager::updateKeyboardAndMouse() {
    m_previous = m_current;
    m_previousMouse = m_currentMouse;
    if (!m_windowFocused) {
        for (auto& key : m_current) key.second = false;
        for (auto& button : m_currentMouse) button.second = false;
        return;
    }

    for (unsigned int k = 0; k < sf::Keyboard::KeyCount; ++k) {
        sf::Keyboard::Key key = static_cast<sf::Keyboard::Key>(k);
        bool isPressed = sf::Keyboard::isKeyPressed(key);
        m_current[key] = isPressed;

        bool wasPressed = false;
        auto prevIt = m_previous.find(key);
        if (prevIt != m_previous.end()) wasPressed = prevIt->second;

        if (isPressed && !wasPressed) {
            m_anyKeyPressed = true;
            m_lastKeyPressed = key;

            TimedInput ti;
            ti.isKeyboard = true;
            ti.key = key;
            ti.isPressed = true;
            ti.timestamp = m_currentTime;
            addToBuffer(ti);

            InputEvent ev;
            ev.type = InputEvent::Type::KeyPressed;
            ev.code = static_cast<int>(key);
            ev.timestamp = m_currentTime;
            m_eventQueue.push_back(ev);
            notifyCallbacks(ev);
        }
        else if (!isPressed && wasPressed) {
            m_anyKeyReleased = true;

            TimedInput ti;
            ti.isKeyboard = true;
            ti.key = key;
            ti.isPressed = false;
            ti.timestamp = m_currentTime;
            addToBuffer(ti);

            InputEvent ev;
            ev.type = InputEvent::Type::KeyReleased;
            ev.code = static_cast<int>(key);
            ev.timestamp = m_currentTime;
            m_eventQueue.push_back(ev);
            notifyCallbacks(ev);
        }
    }

    for (unsigned int b = 0; b < sf::Mouse::ButtonCount; ++b) {
        sf::Mouse::Button button = static_cast<sf::Mouse::Button>(b);
        bool isPressed = sf::Mouse::isButtonPressed(button);
        m_currentMouse[button] = isPressed;

        bool wasPressed = false;
        auto prevIt = m_previousMouse.find(button);
        if (prevIt != m_previousMouse.end()) wasPressed = prevIt->second;

        if (isPressed && !wasPressed) {
            m_anyMousePressed = true;
            m_lastMousePressed = button;

            TimedInput ti;
            ti.isMouse = true;
            ti.mouseButton = button;
            ti.isPressed = true;
            ti.timestamp = m_currentTime;
            addToBuffer(ti);

            InputEvent ev;
            ev.type = InputEvent::Type::MousePressed;
            ev.code = static_cast<int>(button);
            ev.timestamp = m_currentTime;
            m_eventQueue.push_back(ev);
            notifyCallbacks(ev);
        }
        else if (!isPressed && wasPressed) {
            m_anyMouseReleased = true;

            TimedInput ti;
            ti.isMouse = true;
            ti.mouseButton = button;
            ti.isPressed = false;
            ti.timestamp = m_currentTime;
            addToBuffer(ti);

            InputEvent ev;
            ev.type = InputEvent::Type::MouseReleased;
            ev.code = static_cast<int>(button);
            ev.timestamp = m_currentTime;
            m_eventQueue.push_back(ev);
            notifyCallbacks(ev);
        }
    }
}

// =========================================================
// MOUSE DELTA
// =========================================================

void InputManager::updateMouseDelta() {
    if (m_firstMouseUpdate) {
        m_lastMouseX = m_mouseX;
        m_lastMouseY = m_mouseY;
        m_firstMouseUpdate = false;
    }

    m_mouseDelta.x = static_cast<float>(m_mouseX - m_lastMouseX);
    m_mouseDelta.y = static_cast<float>(m_mouseY - m_lastMouseY);

    m_lastMouseX = m_mouseX;
    m_lastMouseY = m_mouseY;
}

// =========================================================
// LECTURE MANETTES (VERSION SDL3)
// =========================================================

void InputManager::updateGamepads() {
    SDL_UpdateGamepads();  // force la mise à jour interne

    // --- Détection connexion/déconnexion ---
    int count = 0;
    SDL_JoystickID* liveIds = SDL_GetGamepads(&count);

    // Vérifie si chaque manette suivie est encore présente
    for (unsigned int i = 0; i < 8; i++) {
        if (!m_gamepads[i].connected) continue;
        bool stillPresent = false;
        if (liveIds) {
            for (int k = 0; k < count; k++) {
                if (liveIds[k] == m_gamepads[i].sdlId) { stillPresent = true; break; }
            }
        }
        if (!stillPresent) {
            SDL_CloseGamepad(m_gamepads[i].sdlHandle);
            m_gamepads[i] = GamepadState{};

            InputEvent ev;
            ev.type = InputEvent::Type::GamepadDisconnected;
            ev.gamepadId = static_cast<int>(i);
            ev.timestamp = m_currentTime;
            m_eventQueue.push_back(ev);
            notifyCallbacks(ev);
            WIN_LOG_INFO("Gamepad disconnected from ID: " + std::to_string(i));
        }
    }

    // Ouvre les nouvelles manettes sur les slots libres
    if (liveIds) {
        for (int k = 0; k < count; k++) {
            bool alreadyTracked = false;
            for (unsigned int i = 0; i < 8; i++) {
                if (m_gamepads[i].connected && m_gamepads[i].sdlId == liveIds[k]) {
                    alreadyTracked = true;
                    break;
                }
            }
            if (alreadyTracked) continue;

            for (unsigned int i = 0; i < 8; i++) {
                if (m_gamepads[i].connected) continue;

                SDL_Gamepad* pad = SDL_OpenGamepad(liveIds[k]);
                if (!pad) break;

                m_gamepads[i] = GamepadState{};
                m_gamepads[i].connected = true;
                m_gamepads[i].sdlHandle = pad;
                m_gamepads[i].sdlId = liveIds[k];
                m_gamepads[i].name = SDL_GetGamepadName(pad) ? SDL_GetGamepadName(pad) : ("Gamepad " + std::to_string(i));

                SDL_GamepadType type = SDL_GetGamepadType(pad);
                m_gamepads[i].isPlayStation = (type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5);
                m_gamepads[i].isNintendo    = (type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO ||
                                               type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT ||
                                               type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT ||
                                               type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR);
                m_gamepads[i].isXbox        = (type == SDL_GAMEPAD_TYPE_XBOX360 || type == SDL_GAMEPAD_TYPE_XBOXONE);

                WIN_LOG_INFO("Gamepad connected: " + m_gamepads[i].name + " (ID: " + std::to_string(i) + ")");

                InputEvent ev;
                ev.type = InputEvent::Type::GamepadConnected;
                ev.gamepadId = static_cast<int>(i);
                ev.timestamp = m_currentTime;
                m_eventQueue.push_back(ev);
                notifyCallbacks(ev);
                break;
            }
        }
        SDL_free(liveIds);
    }

    // --- Lecture des états pour chaque manette connectée ---
    for (unsigned int i = 0; i < 8; i++) {
        if (!m_gamepads[i].connected) continue;

        m_gamepads[i].buttonPrevious = m_gamepads[i].buttonCurrent;
        m_gamepads[i].dpadXPrev = m_gamepads[i].dpadX;
        m_gamepads[i].dpadYPrev = m_gamepads[i].dpadY;
        m_gamepads[i].axisPrevious = {{
            m_gamepads[i].axisLeft_X, m_gamepads[i].axisLeft_Y,
            m_gamepads[i].axisRight_X, m_gamepads[i].axisRight_Y,
            m_gamepads[i].axisTriggerL, m_gamepads[i].axisTriggerR,
            m_gamepads[i].dpadX, m_gamepads[i].dpadY
        }};

        SDL_Gamepad* pad = m_gamepads[i].sdlHandle;

        // Boutons
        for (unsigned int btn = 0; btn < SDL_GAMEPAD_BUTTON_COUNT; btn++) {
            bool isPressed = SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(btn));
            m_gamepads[i].buttonCurrent[btn] = isPressed;

            bool wasPressed = false;
            auto prevIt = m_gamepads[i].buttonPrevious.find(btn);
            if (prevIt != m_gamepads[i].buttonPrevious.end()) wasPressed = prevIt->second;

            if (isPressed && !wasPressed) {
                m_anyGamepadPressed = true;
                m_lastGamepadButton = btn;
                m_lastGamepadId = static_cast<int>(i);

                // Gestion du remapping interactif
                if (m_isRemapping && i == m_remappingGamepadId && !m_remappingAction.empty()) {
                    auto mapping = m_customMappings.find(i);
                    if (mapping == m_customMappings.end()) {
                        GamepadMapping custom = getGenericMapping();
                        custom.name = "Custom";
                        custom.gamepadId = "custom";
                        mapping = m_customMappings.emplace(i, std::move(custom)).first;
                    }
                    mapping->second.actions[m_remappingAction] = btn;
                    WIN_LOG_INFO("Remapped action '" + m_remappingAction + "' to button " + std::to_string(btn));
                    stopRemapping();
                }

                TimedInput ti;
                ti.isGamepad = true; ti.gamepadButton = btn; ti.gamepadId = static_cast<int>(i);
                ti.isPressed = true; ti.timestamp = m_currentTime;
                addToBuffer(ti);

                InputEvent ev;
                ev.type = InputEvent::Type::GamepadPressed;
                ev.code = static_cast<int>(btn); ev.gamepadId = static_cast<int>(i); ev.timestamp = m_currentTime;
                m_eventQueue.push_back(ev);
                notifyCallbacks(ev);
            }
            else if (!isPressed && wasPressed) {
                m_anyGamepadReleased = true;

                TimedInput ti;
                ti.isGamepad = true; ti.gamepadButton = btn; ti.gamepadId = static_cast<int>(i);
                ti.isPressed = false; ti.timestamp = m_currentTime;
                addToBuffer(ti);

                InputEvent ev;
                ev.type = InputEvent::Type::GamepadReleased;
                ev.code = static_cast<int>(btn); ev.gamepadId = static_cast<int>(i); ev.timestamp = m_currentTime;
                m_eventQueue.push_back(ev);
                notifyCallbacks(ev);
            }
        }

        // Axes (normalisés entre -100 et 100)
        m_gamepads[i].axisLeft_X  = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX)  / 327.67f;
        m_gamepads[i].axisLeft_Y  = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY)  / 327.67f;
        if (m_gamepads[i].invertLeftY) m_gamepads[i].axisLeft_Y = -m_gamepads[i].axisLeft_Y;

        m_gamepads[i].axisRight_X = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX) / 327.67f;
        m_gamepads[i].axisRight_Y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY) / 327.67f;
        if (m_gamepads[i].invertRightY) m_gamepads[i].axisRight_Y = -m_gamepads[i].axisRight_Y;

        m_gamepads[i].axisTriggerL = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)  / 327.67f;
        m_gamepads[i].axisTriggerR = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) / 327.67f;

        // D-Pad via boutons
        m_gamepads[i].dpadX = 0.f;
        m_gamepads[i].dpadY = 0.f;
        if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT))  m_gamepads[i].dpadX = -100.f;
        if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) m_gamepads[i].dpadX =  100.f;
        if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP))    m_gamepads[i].dpadY = -100.f;
        if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN))  m_gamepads[i].dpadY =  100.f;
    }
}

void InputManager::updateInjectedInputs() {
    m_injectedKeyPrevious = m_injectedKeyCurrent;
    m_injectedMousePrevious = m_injectedMouseCurrent;
    for (auto& gamepad : m_injectedGamepads) {
        gamepad.buttonPrevious = gamepad.buttonCurrent;
        gamepad.axisPrevious = gamepad.axisCurrent;
    }

    std::vector<TimedInput> pending;
    pending.swap(m_pendingInjectedInputs);
    for (TimedInput input : pending) {
        input.timestamp = m_currentTime;
        if (input.isKeyboard) {
            m_injectedKeyCurrent[input.key] = input.isPressed;
            if (input.isPressed) {
                m_anyKeyPressed = true;
                m_lastKeyPressed = input.key;
            } else {
                m_anyKeyReleased = true;
            }
        } else if (input.isMouse) {
            m_injectedMouseCurrent[input.mouseButton] = input.isPressed;
            if (input.isPressed) {
                m_anyMousePressed = true;
                m_lastMousePressed = input.mouseButton;
            } else {
                m_anyMouseReleased = true;
            }
        } else if (input.isMouseWheel) {
            // Wheel events are transient and only enter the ordered input buffer.
        } else if (input.isGamepadAxis) {
            auto& gamepad = m_injectedGamepads[static_cast<size_t>(input.gamepadId)];
            const auto axis = static_cast<size_t>(input.gamepadAxis);
            gamepad.axisCurrent[axis] = input.axisValue;
            gamepad.axisSet[axis] = true;
            gamepad.connected = true;
        } else if (input.isGamepad) {
            auto& gamepad = m_injectedGamepads[static_cast<size_t>(input.gamepadId)];
            gamepad.buttonCurrent[input.gamepadButton] = input.isPressed;
            gamepad.connected = true;
            if (input.isPressed) {
                m_anyGamepadPressed = true;
                m_lastGamepadButton = input.gamepadButton;
                m_lastGamepadId = input.gamepadId;
            } else {
                m_anyGamepadReleased = true;
                m_lastGamepadButton = input.gamepadButton;
                m_lastGamepadId = input.gamepadId;
            }
        }
        addToBuffer(input);
        m_frameInjectedInputs.push_back(input);
    }
}

bool InputManager::isKeyDown(sf::Keyboard::Key key) const {
    const auto physical = m_current.find(key);
    const auto injected = m_injectedKeyCurrent.find(key);
    return (physical != m_current.end() && physical->second) ||
           (injected != m_injectedKeyCurrent.end() && injected->second);
}

bool InputManager::isMouseDown(sf::Mouse::Button button) const {
    const auto physical = m_currentMouse.find(button);
    const auto injected = m_injectedMouseCurrent.find(button);
    return (physical != m_currentMouse.end() && physical->second) ||
           (injected != m_injectedMouseCurrent.end() && injected->second);
}

// =========================================================
// RACCOURCIS
// =========================================================

void InputManager::bindShortcut(KeyShortcut shortcut, std::function<void()> callback) {
    m_shortcuts[shortcut] = callback;
    m_shortcutPressed[shortcut] = false;
}

void InputManager::unbindShortcut(KeyShortcut shortcut) {
    m_shortcuts.erase(shortcut);
    m_shortcutPressed.erase(shortcut);
}

bool InputManager::isShortcutPressed(KeyShortcut shortcut) const {
    if (m_inputsBlocked) return false;
    auto it = m_shortcutPressed.find(shortcut);
    return it != m_shortcutPressed.end() && it->second;
}

void InputManager::clearShortcuts() {
    m_shortcuts.clear();
    m_shortcutPressed.clear();
}

void InputManager::bindCommonShortcuts() {
    const int first = static_cast<int>(KeyShortcut::Ctrl_C);
    const int last = static_cast<int>(KeyShortcut::PageDown);
    for (int value = first; value <= last; ++value) {
        const auto shortcut = static_cast<KeyShortcut>(value);
        m_shortcuts.try_emplace(shortcut, std::function<void()>{});
        m_shortcutPressed.try_emplace(shortcut, false);
    }
}

void InputManager::bindEditorShortcuts() {
    const KeyShortcut shortcuts[] = {
        KeyShortcut::Ctrl_S, KeyShortcut::Ctrl_O, KeyShortcut::Ctrl_Z,
        KeyShortcut::Ctrl_Y, KeyShortcut::Ctrl_C, KeyShortcut::Ctrl_V,
        KeyShortcut::Ctrl_X, KeyShortcut::Delete, KeyShortcut::F5,
        KeyShortcut::F6, KeyShortcut::F7, KeyShortcut::F8
    };
    for (const auto shortcut : shortcuts) {
        m_shortcuts.try_emplace(shortcut, std::function<void()>{});
        m_shortcutPressed.try_emplace(shortcut, false);
    }
}

void InputManager::bindDebugShortcuts() {
    const KeyShortcut shortcuts[] = {
        KeyShortcut::F1, KeyShortcut::F2, KeyShortcut::F5, KeyShortcut::F9,
        KeyShortcut::F10, KeyShortcut::F11, KeyShortcut::Shift_F11,
        KeyShortcut::Ctrl_F5
    };
    for (const auto shortcut : shortcuts) {
        m_shortcuts.try_emplace(shortcut, std::function<void()>{});
        m_shortcutPressed.try_emplace(shortcut, false);
    }
}

void InputManager::updateShortcuts() {
    for (auto& pair : m_shortcutPressed) {
        pair.second = false;
    }
    if (m_inputsBlocked) return;

    bool ctrl = isKeyHeld(sf::Keyboard::Key::LControl) || isKeyHeld(sf::Keyboard::Key::RControl) ||
                isKeyPressed(sf::Keyboard::Key::LControl) || isKeyPressed(sf::Keyboard::Key::RControl);
    bool alt = isKeyHeld(sf::Keyboard::Key::LAlt) || isKeyHeld(sf::Keyboard::Key::RAlt) ||
               isKeyPressed(sf::Keyboard::Key::LAlt) || isKeyPressed(sf::Keyboard::Key::RAlt);
    bool shift = isKeyHeld(sf::Keyboard::Key::LShift) || isKeyHeld(sf::Keyboard::Key::RShift) ||
                 isKeyPressed(sf::Keyboard::Key::LShift) || isKeyPressed(sf::Keyboard::Key::RShift);
    bool noMod = !ctrl && !alt && !shift;

    std::vector<std::function<void()>> callbacks;
    for (const auto& pair : m_shortcuts) {
        KeyShortcut shortcut = pair.first;
        bool pressed = false;

        switch (shortcut) {
            case KeyShortcut::Ctrl_C: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::C); break;
            case KeyShortcut::Ctrl_V: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::V); break;
            case KeyShortcut::Ctrl_X: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::X); break;
            case KeyShortcut::Ctrl_Z: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::Z); break;
            case KeyShortcut::Ctrl_Y: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::Y); break;
            case KeyShortcut::Ctrl_A: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::A); break;
            case KeyShortcut::Ctrl_S: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::S); break;
            case KeyShortcut::Ctrl_O: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::O); break;
            case KeyShortcut::Ctrl_N: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::N); break;
            case KeyShortcut::Ctrl_Q: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::Q); break;
            case KeyShortcut::Ctrl_W: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::W); break;
            case KeyShortcut::Ctrl_E: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::E); break;
            case KeyShortcut::Ctrl_R: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::R); break;
            case KeyShortcut::Ctrl_T: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::T); break;
            case KeyShortcut::Ctrl_P: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::P); break;
            case KeyShortcut::Ctrl_F5: pressed = ctrl && !alt && isKeyPressed(sf::Keyboard::Key::F5); break;
            case KeyShortcut::Alt_Tab: pressed = alt && !ctrl && isKeyPressed(sf::Keyboard::Key::Tab); break;
            case KeyShortcut::Alt_F4: pressed = alt && !ctrl && isKeyPressed(sf::Keyboard::Key::F4); break;
            case KeyShortcut::Alt_Enter: pressed = alt && !ctrl && isKeyPressed(sf::Keyboard::Key::Enter); break;
            case KeyShortcut::Shift_Tab: pressed = shift && !ctrl && !alt && isKeyPressed(sf::Keyboard::Key::Tab); break;
            case KeyShortcut::Shift_Delete: pressed = shift && !ctrl && !alt && isKeyPressed(sf::Keyboard::Key::Delete); break;
            case KeyShortcut::Shift_F11: pressed = shift && !ctrl && !alt && isKeyPressed(sf::Keyboard::Key::F11); break;
            case KeyShortcut::F1: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F1); break;
            case KeyShortcut::F2: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F2); break;
            case KeyShortcut::F3: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F3); break;
            case KeyShortcut::F4: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F4); break;
            case KeyShortcut::F5: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F5); break;
            case KeyShortcut::F6: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F6); break;
            case KeyShortcut::F7: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F7); break;
            case KeyShortcut::F8: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F8); break;
            case KeyShortcut::F9: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F9); break;
            case KeyShortcut::F10: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F10); break;
            case KeyShortcut::F11: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F11); break;
            case KeyShortcut::F12: pressed = noMod && isKeyPressed(sf::Keyboard::Key::F12); break;
            case KeyShortcut::Space: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Space); break;
            case KeyShortcut::Enter: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Enter); break;
            case KeyShortcut::Escape: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Escape); break;
            case KeyShortcut::Tab: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Tab); break;
            case KeyShortcut::Backspace: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Backspace); break;
            case KeyShortcut::Delete: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Delete); break;
            case KeyShortcut::Insert: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Insert); break;
            case KeyShortcut::Pause: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Pause); break;
            case KeyShortcut::Up: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Up); break;
            case KeyShortcut::Down: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Down); break;
            case KeyShortcut::Left: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Left); break;
            case KeyShortcut::Right: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Right); break;
            case KeyShortcut::Home: pressed = noMod && isKeyPressed(sf::Keyboard::Key::Home); break;
            case KeyShortcut::End: pressed = noMod && isKeyPressed(sf::Keyboard::Key::End); break;
            case KeyShortcut::PageUp: pressed = noMod && isKeyPressed(sf::Keyboard::Key::PageUp); break;
            case KeyShortcut::PageDown: pressed = noMod && isKeyPressed(sf::Keyboard::Key::PageDown); break;
            default: break;
        }

        m_shortcutPressed[shortcut] = pressed;
        if (pressed && pair.second) {
            callbacks.push_back(pair.second);
        }
    }
    for (const auto& callback : callbacks) callback();
}

// =========================================================
// DIRECTIONS
// =========================================================

Direction8Way InputManager::getCurrentDirection() const {
    if (m_inputsBlocked) return Direction8Way::Neutral;

    bool up = false, down = false, left = false, right = false;

    if (m_directionBinding.useGamepad &&
        isGamepadConnected(m_directionBinding.gamepadId)) {
        const unsigned int gamepadId = m_directionBinding.gamepadId;
        if (m_directionBinding.useDpad) {
            const float dx = getDpadX(gamepadId);
            const float dy = getDpadY(gamepadId);
            if (dy < -50.f) up = true;
            if (dy > 50.f) down = true;
            if (dx < -50.f) left = true;
            if (dx > 50.f) right = true;
        }
        const float lx = m_directionBinding.useLeftStick
            ? mappedGamepadAxis(gamepadId, GamepadAxis::LeftX) : 0.f;
        const float ly = m_directionBinding.useLeftStick
            ? mappedGamepadAxis(gamepadId, GamepadAxis::LeftY) : 0.f;
        if (std::abs(lx) >= m_deadzone || std::abs(ly) >= m_deadzone) {
            if (ly < -m_deadzone) up = true;
            if (ly >  m_deadzone) down = true;
            if (lx < -m_deadzone) left = true;
            if (lx >  m_deadzone) right = true;
        }
    }

    if (m_directionBinding.useKeyboard && !up && !down && !left && !right) {
        up = isKeyDown(m_directionBinding.keyboardKeys[0]);
        down = isKeyDown(m_directionBinding.keyboardKeys[1]);
        left = isKeyDown(m_directionBinding.keyboardKeys[2]);
        right = isKeyDown(m_directionBinding.keyboardKeys[3]);
    }

    if (up && down) { up = false; down = false; }
    if (left && right) { left = false; right = false; }

    if (up && left) return Direction8Way::UpLeft;
    if (up && right) return Direction8Way::UpRight;
    if (down && left) return Direction8Way::DownLeft;
    if (down && right) return Direction8Way::DownRight;
    if (up) return Direction8Way::Up;
    if (down) return Direction8Way::Down;
    if (left) return Direction8Way::Left;
    if (right) return Direction8Way::Right;

    return Direction8Way::Neutral;
}

void InputManager::setDirectionBinding(const DirectionBinding& binding) {
    if (binding.gamepadId >= 8) {
        WIN_LOG_WARNING("Ignoring direction binding with invalid gamepad ID");
        return;
    }
    for (const auto key : binding.keyboardKeys) {
        const int value = static_cast<int>(key);
        if (key != sf::Keyboard::Key::Unknown &&
            (value < 0 || value >= sf::Keyboard::KeyCount)) {
            WIN_LOG_WARNING("Ignoring direction binding with invalid keyboard key");
            return;
        }
    }
    m_directionBinding = binding;
}

std::string InputManager::getDirectionName(Direction8Way dir) const {
    switch (dir) {
        case Direction8Way::Neutral: return "Neutral";
        case Direction8Way::Up: return "Up";
        case Direction8Way::UpRight: return "UpRight";
        case Direction8Way::Right: return "Right";
        case Direction8Way::DownRight: return "DownRight";
        case Direction8Way::Down: return "Down";
        case Direction8Way::DownLeft: return "DownLeft";
        case Direction8Way::Left: return "Left";
        case Direction8Way::UpLeft: return "UpLeft";
        default: return "Unknown";
    }
}

// =========================================================
// INPUT BUFFER
// =========================================================

void InputManager::addToBuffer(TimedInput input) {
    input.seqId = m_nextInputSeq++;
    m_inputBuffer.push_back(input);
    clearOldBuffer();
}

void InputManager::clearOldBuffer() {
    m_inputBuffer.erase(
        std::remove_if(m_inputBuffer.begin(), m_inputBuffer.end(),
            [this](const TimedInput& input) {
                return m_currentTime - input.timestamp > m_bufferDuration;
            }),
        m_inputBuffer.end());
}

void InputManager::clearInputBuffer() {
    m_inputBuffer.clear();
}

std::vector<TimedInput> InputManager::getInputsSince(float seconds) const {
    std::vector<TimedInput> result;
    float cutoff = m_currentTime - seconds;
    for (const auto& input : m_inputBuffer) {
        if (input.timestamp >= cutoff) {
            result.push_back(input);
        }
    }
    return result;
}

bool InputManager::wasKeyPressedInBuffer(sf::Keyboard::Key key, float seconds) const {
    float cutoff = m_currentTime - seconds;
    for (const auto& input : m_inputBuffer) {
        if (input.isKeyboard && input.key == key && input.isPressed && input.timestamp >= cutoff) {
            return true;
        }
    }
    return false;
}

bool InputManager::wasSequenceInBuffer(const std::vector<sf::Keyboard::Key>& sequence, float seconds) const {
    if (sequence.empty()) return false;

    float cutoff = m_currentTime - seconds;
    size_t seqIndex = 0;

    for (const auto& input : m_inputBuffer) {
        if (input.timestamp < cutoff) continue;
        if (!input.isKeyboard || !input.isPressed) continue;

        if (input.key == sequence[seqIndex]) {
            seqIndex++;
            if (seqIndex >= sequence.size()) {
                return true;
            }
        } else {
            seqIndex = (input.key == sequence[0]) ? 1 : 0;
        }
    }
    return false;
}

// =========================================================
// COMBO SYSTEM
// =========================================================

bool InputManager::checkComboElement(const ComboElement& element, const TimedInput& input) {
    switch (element.type) {
        case ComboElement::Type::Key:
            return input.isKeyboard && input.isPressed && input.key == element.key;

        case ComboElement::Type::Direction:
            if (input.isDirection && input.isPressed) {
                return input.direction == element.direction;
            }
            return false;

        case ComboElement::Type::AnyKey:
            return input.isKeyboard && input.isPressed;

        case ComboElement::Type::AnyDirection:
            return input.isDirection && input.isPressed && input.direction != Direction8Way::Neutral;

        case ComboElement::Type::Hold:
            return input.isKeyboard && input.isPressed && input.key == element.key;

        case ComboElement::Type::Release:
            return input.isKeyboard && !input.isPressed && input.key == element.key;

        case ComboElement::Type::MouseButton:
            return input.isMouse && input.isPressed &&
                   input.mouseButton == element.mouseButton;

        case ComboElement::Type::GamepadButton:
            return input.isGamepad && input.isPressed &&
                   input.gamepadId == element.gamepadId &&
                   input.gamepadButton == element.gamepadButton;

        case ComboElement::Type::MouseWheel:
            return input.isMouseWheel && input.mouseWheel == element.mouseWheel &&
                   input.wheelDelta * static_cast<float>(element.wheelSign) > 0.f;

        default:
            return false;
    }
}

bool InputManager::checkComboSequence(const Combo& combo, float dt) {
    if (combo.sequence.empty()) return false;

    // Vérification des tags requis sur le joueur
    for (const auto& tag : combo.requiredTags) {
        if (!hasPlayerTag(tag)) {
            m_comboStepIndex[combo.id] = 0;
            m_comboHoldTimer[combo.id] = 0.f;
            m_comboProgress[combo.id] = 0.f;
            return false;
        }
    }

    size_t& step = m_comboStepIndex[combo.id];
    float& startTime = m_comboStartTime[combo.id];
    float& stepTime = m_comboStepTime[combo.id];
    uint64_t& lastSeqId = m_comboLastSeqId[combo.id];
    float& holdTimer = m_comboHoldTimer[combo.id];

    // Vérification des timeouts uniquement si le combo a déjà démarré (step > 0)
    if (step > 0) {
        if (m_currentTime - startTime > combo.maxTotalTime) {
            step = 0;
            holdTimer = 0.f;
            m_comboProgress[combo.id] = 0.f;
        } else if (step < combo.sequence.size()) {
            const ComboElement& cur = combo.sequence[step];
            if (cur.type != ComboElement::Type::Hold && (m_currentTime - stepTime > cur.maxTime)) {
                if (cur.optional) {
                    step++;
                    stepTime = m_currentTime;
                    if (step >= combo.sequence.size()) {
                        return true;
                    }
                } else {
                    step = 0;
                    holdTimer = 0.f;
                    m_comboProgress[combo.id] = 0.f;
                }
            }
        }
    }

    // Cas spécial : l'étape courante est un maintien continu (Hold)
    if (step < combo.sequence.size() && combo.sequence[step].type == ComboElement::Type::Hold) {
        const ComboElement& cur = combo.sequence[step];
        const bool held = isKeyDown(cur.key);
        if (held) {
            if (step == 0 && holdTimer == 0.f) {
                startTime = m_currentTime;
                stepTime = m_currentTime;
            }
            holdTimer += dt;
            if (holdTimer >= cur.holdTime) {
                holdTimer = 0.f;
                step++;
                stepTime = m_currentTime;
                float prog = static_cast<float>(step) / static_cast<float>(combo.sequence.size());
                m_comboProgress[combo.id] = prog;
                m_pendingComboProgress.emplace_back(combo.id, prog);
                if (step >= combo.sequence.size()) {
                    return true;
                }
            }
            return false;
        } else {
            if (holdTimer > 0.f) {
                if (cur.optional) {
                    holdTimer = 0.f;
                    step++;
                    stepTime = m_currentTime;
                    if (step >= combo.sequence.size()) return true;
                } else {
                    holdTimer = 0.f;
                    step = 0;
                    m_comboProgress[combo.id] = 0.f;
                }
            }
        }
    }

    // Parcours des nouveaux inputs non encore consommés par ce combo
    for (const auto& input : m_inputBuffer) {
        if (input.seqId <= lastSeqId) continue;
        if (step >= combo.sequence.size()) break;

        // Ignorer les événements qui ne correspondent à aucune entrée pertinente (ex: relâchement quand on attend Key)
        const ComboElement& cur = combo.sequence[step];
        if (cur.type == ComboElement::Type::Hold) {
            // Déjà géré ci-dessus par maintien continu
            continue;
        }

        // Si le combo est déjà entamé, vérifier les délais par rapport au timestamp de l'input
        if (step > 0) {
            if ((input.timestamp - startTime > combo.maxTotalTime) ||
                (input.timestamp - stepTime > cur.maxTime)) {
                if (cur.optional) {
                    step++;
                    stepTime = input.timestamp;
                    if (step >= combo.sequence.size()) {
                        lastSeqId = input.seqId;
                        return true;
                    }
                } else {
                    step = 0;
                    holdTimer = 0.f;
                    m_comboProgress[combo.id] = 0.f;
                }
            }
        }

        const ComboElement& activeElem = combo.sequence[step];
        if (checkComboElement(activeElem, input)) {
            if (step == 0) {
                startTime = input.timestamp;
            }
            stepTime = input.timestamp;
            lastSeqId = input.seqId;
            step++;

            float prog = static_cast<float>(step) / static_cast<float>(combo.sequence.size());
            m_comboProgress[combo.id] = prog;
            m_pendingComboProgress.emplace_back(combo.id, prog);

            if (step >= combo.sequence.size()) {
                return true;
            }
        }
        else if (activeElem.optional && (step + 1 < combo.sequence.size()) &&
                 checkComboElement(combo.sequence[step + 1], input)) {
            if (step == 0) {
                startTime = input.timestamp;
            }
            stepTime = input.timestamp;
            lastSeqId = input.seqId;
            step += 2;

            float prog = static_cast<float>(step) / static_cast<float>(combo.sequence.size());
            m_comboProgress[combo.id] = prog;
            m_pendingComboProgress.emplace_back(combo.id, prog);

            if (step >= combo.sequence.size()) {
                return true;
            }
        }
    }

    return false;
}

void InputManager::updateCombos(float dt) {
    m_pendingComboProgress.clear();
    if (m_inputsBlocked || m_replayMode == ReplayMode::Paused || m_combos.empty()) return;

    std::vector<Combo> sorted;
    sorted.reserve(m_combos.size());
    for (const auto& pair : m_combos) {
        sorted.push_back(pair.second);
    }
    std::sort(sorted.begin(), sorted.end(), [](const Combo& a, const Combo& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        return a.id < b.id;
    });

    for (const Combo& combo : sorted) {
        if (m_combos.find(combo.id) == m_combos.end()) continue;

        if (m_comboStepIndex.find(combo.id) == m_comboStepIndex.end()) {
            m_comboStepIndex[combo.id] = 0;
            m_comboStartTime[combo.id] = m_currentTime;
            m_comboStepTime[combo.id] = m_currentTime;
            m_comboLastSeqId[combo.id] = 0;
            m_comboHoldTimer[combo.id] = 0.f;
            m_comboProgress[combo.id] = 0.f;
        }

        const bool triggered = checkComboSequence(combo, dt);
        const auto progressEvents = std::move(m_pendingComboProgress);
        m_pendingComboProgress.clear();

        if (triggered) {
            m_comboLastTriggerTime[combo.id] = m_currentTime;
            m_comboStepIndex[combo.id] = 0;
            m_comboHoldTimer[combo.id] = 0.f;
            m_comboStartTime[combo.id] = m_currentTime;
            m_comboStepTime[combo.id] = m_currentTime;
            m_comboProgress[combo.id] = 0.f;
        }

        for (const auto& progress : progressEvents) {
            const auto current = m_combos.find(progress.first);
            if (current != m_combos.end() && current->second.onProgress) {
                const auto callback = current->second.onProgress;
                callback(progress.second);
            }
        }

        if (triggered && m_combos.find(combo.id) != m_combos.end()) {
            const auto globalCallback = m_callbacks.onComboTriggered;
            if (combo.onTrigger) combo.onTrigger();
            if (globalCallback) globalCallback(combo.id);

            if (!combo.cancelable) {
                break;
            }
        }
    }
}

void InputManager::addCombo(const Combo& combo) {
    m_combos[combo.id] = combo;
    m_comboStepIndex[combo.id] = 0;
    m_comboStartTime[combo.id] = m_currentTime;
    m_comboStepTime[combo.id] = m_currentTime;
    m_comboLastSeqId[combo.id] =
        m_inputBuffer.empty() ? 0 : m_inputBuffer.back().seqId;
    m_comboHoldTimer[combo.id] = 0.f;
    m_comboProgress[combo.id] = 0.f;
    WIN_LOG_INFO("Combo registered: " + combo.id);
}

void InputManager::removeCombo(const std::string& id) {
    m_combos.erase(id);
    m_comboProgress.erase(id);
    m_comboStartTime.erase(id);
    m_comboStepTime.erase(id);
    m_comboStepIndex.erase(id);
    m_comboLastSeqId.erase(id);
    m_comboHoldTimer.erase(id);
    m_comboLastTriggerTime.erase(id);
}

bool InputManager::hasCombo(const std::string& id) const {
    return m_combos.find(id) != m_combos.end();
}

Combo* InputManager::getCombo(const std::string& id) {
    auto it = m_combos.find(id);
    return it != m_combos.end() ? &it->second : nullptr;
}

void InputManager::clearCombos() {
    m_combos.clear();
    m_comboProgress.clear();
    m_comboStartTime.clear();
    m_comboStepTime.clear();
    m_comboStepIndex.clear();
    m_comboLastSeqId.clear();
    m_comboHoldTimer.clear();
    m_comboLastTriggerTime.clear();
    m_pendingComboProgress.clear();
}

Combo& InputManager::createCombo(const std::string& id, const std::string& name) {
    Combo combo;
    combo.id = id;
    combo.name = name;
    m_combos[id] = combo;
    m_comboStepIndex[id] = 0;
    m_comboStartTime[id] = m_currentTime;
    m_comboStepTime[id] = m_currentTime;
    m_comboLastSeqId[id] =
        m_inputBuffer.empty() ? 0 : m_inputBuffer.back().seqId;
    m_comboHoldTimer[id] = 0.f;
    m_comboProgress[id] = 0.f;
    return m_combos[id];
}

Combo& InputManager::addKeyElement(Combo& combo, sf::Keyboard::Key key, float maxTime, bool optional) {
    ComboElement elem;
    elem.type = ComboElement::Type::Key;
    elem.key = key;
    elem.maxTime = maxTime;
    elem.optional = optional;
    combo.sequence.push_back(elem);
    return combo;
}

Combo& InputManager::addDirectionElement(Combo& combo, Direction8Way dir, float maxTime, bool optional) {
    ComboElement elem;
    elem.type = ComboElement::Type::Direction;
    elem.direction = dir;
    elem.maxTime = maxTime;
    elem.optional = optional;
    combo.sequence.push_back(elem);
    return combo;
}

Combo& InputManager::addAnyKeyElement(Combo& combo, float maxTime, bool optional) {
    ComboElement elem;
    elem.type = ComboElement::Type::AnyKey;
    elem.maxTime = maxTime;
    elem.optional = optional;
    combo.sequence.push_back(elem);
    return combo;
}

Combo& InputManager::addHoldElement(Combo& combo, sf::Keyboard::Key key, float holdTime, bool optional) {
    ComboElement elem;
    elem.type = ComboElement::Type::Hold;
    elem.key = key;
    elem.holdTime = holdTime;
    elem.optional = optional;
    combo.sequence.push_back(elem);
    return combo;
}

Combo& InputManager::addReleaseElement(Combo& combo, sf::Keyboard::Key key, bool optional) {
    ComboElement elem;
    elem.type = ComboElement::Type::Release;
    elem.key = key;
    elem.optional = optional;
    combo.sequence.push_back(elem);
    return combo;
}

Combo& InputManager::addMouseButtonElement(Combo& combo, sf::Mouse::Button button,
                                            float maxTime, bool optional) {
    ComboElement elem;
    elem.type = ComboElement::Type::MouseButton;
    elem.mouseButton = button;
    elem.maxTime = maxTime;
    elem.optional = optional;
    combo.sequence.push_back(elem);
    return combo;
}

Combo& InputManager::addGamepadButtonElement(Combo& combo, unsigned int gamepadId,
                                              unsigned int button, float maxTime,
                                              bool optional) {
    ComboElement elem;
    elem.type = ComboElement::Type::GamepadButton;
    elem.gamepadId = static_cast<int>(gamepadId);
    elem.gamepadButton = button;
    elem.maxTime = maxTime;
    elem.optional = optional;
    combo.sequence.push_back(elem);
    return combo;
}

Combo& InputManager::addMouseWheelElement(Combo& combo, sf::Mouse::Wheel wheel,
                                           int sign, float maxTime, bool optional) {
    ComboElement elem;
    elem.type = ComboElement::Type::MouseWheel;
    elem.mouseWheel = wheel;
    elem.wheelSign = sign < 0 ? -1 : 1;
    elem.maxTime = maxTime;
    elem.optional = optional;
    combo.sequence.push_back(elem);
    return combo;
}

void InputManager::addPlayerTag(const std::string& tag) {
    if (std::find(m_playerTags.begin(), m_playerTags.end(), tag) == m_playerTags.end()) {
        m_playerTags.push_back(tag);
    }
}

void InputManager::removePlayerTag(const std::string& tag) {
    auto it = std::find(m_playerTags.begin(), m_playerTags.end(), tag);
    if (it != m_playerTags.end()) {
        m_playerTags.erase(it);
    }
}

bool InputManager::hasPlayerTag(const std::string& tag) const {
    return std::find(m_playerTags.begin(), m_playerTags.end(), tag) != m_playerTags.end();
}

void InputManager::clearPlayerTags() {
    m_playerTags.clear();
}

// =========================================================
// CLAVIER
// =========================================================

void InputManager::bind(const std::string& action, sf::Keyboard::Key key) {
    m_bindings[action] = key;
}

void InputManager::unbind(const std::string& action) {
    m_bindings.erase(action);
}

bool InputManager::isActionPressed(const std::string& action) const {
    if (m_inputsBlocked) return false;
    auto it = m_bindings.find(action);
    if (it == m_bindings.end()) return false;
    return isKeyPressed(it->second);
}

bool InputManager::isActionHeld(const std::string& action) const {
    if (m_inputsBlocked) return false;
    auto it = m_bindings.find(action);
    if (it == m_bindings.end()) return false;
    return isKeyHeld(it->second);
}

bool InputManager::isActionReleased(const std::string& action) const {
    if (m_inputsBlocked) return false;
    auto it = m_bindings.find(action);
    if (it == m_bindings.end()) return false;
    return isKeyReleased(it->second);
}

bool InputManager::isKeyPressed(sf::Keyboard::Key key) const {
    if (m_inputsBlocked) return false;
    const auto physicalPrevious = m_previous.find(key);
    const auto injectedPrevious = m_injectedKeyPrevious.find(key);
    const bool curr = isKeyDown(key);
    const bool prev = (physicalPrevious != m_previous.end() && physicalPrevious->second) ||
                      (injectedPrevious != m_injectedKeyPrevious.end() && injectedPrevious->second);
    return curr && !prev;
}

bool InputManager::isKeyHeld(sf::Keyboard::Key key) const {
    if (m_inputsBlocked) return false;
    const auto physicalPrevious = m_previous.find(key);
    const auto injectedPrevious = m_injectedKeyPrevious.find(key);
    const bool curr = isKeyDown(key);
    const bool prev = (physicalPrevious != m_previous.end() && physicalPrevious->second) ||
                      (injectedPrevious != m_injectedKeyPrevious.end() && injectedPrevious->second);
    return curr && prev;
}

bool InputManager::isKeyReleased(sf::Keyboard::Key key) const {
    if (m_inputsBlocked) return false;
    const auto physicalPrevious = m_previous.find(key);
    const auto injectedPrevious = m_injectedKeyPrevious.find(key);
    const bool curr = isKeyDown(key);
    const bool prev = (physicalPrevious != m_previous.end() && physicalPrevious->second) ||
                      (injectedPrevious != m_injectedKeyPrevious.end() && injectedPrevious->second);
    return !curr && prev;
}

// =========================================================
// MÉTHODES BASÉES SUR LES ÉVÉNEMENTS
// =========================================================

bool InputManager::isKeyJustPressed(sf::Keyboard::Key key) const {
    if (m_inputsBlocked) return false;
    for (const auto& ev : m_eventQueue) {
        if (ev.type == InputEvent::Type::KeyPressed && ev.code == static_cast<int>(key)) {
            return true;
        }
    }
    return false;
}

bool InputManager::isKeyJustReleased(sf::Keyboard::Key key) const {
    if (m_inputsBlocked) return false;
    for (const auto& ev : m_eventQueue) {
        if (ev.type == InputEvent::Type::KeyReleased && ev.code == static_cast<int>(key)) {
            return true;
        }
    }
    return false;
}

bool InputManager::isMouseJustPressed(sf::Mouse::Button button) const {
    if (m_inputsBlocked) return false;
    for (const auto& ev : m_eventQueue) {
        if (ev.type == InputEvent::Type::MousePressed && ev.code == static_cast<int>(button)) {
            return true;
        }
    }
    return false;
}

bool InputManager::isMouseJustReleased(sf::Mouse::Button button) const {
    if (m_inputsBlocked) return false;
    for (const auto& ev : m_eventQueue) {
        if (ev.type == InputEvent::Type::MouseReleased && ev.code == static_cast<int>(button)) {
            return true;
        }
    }
    return false;
}

bool InputManager::isAnyKeyJustPressed() const {
    if (m_inputsBlocked) return false;
    for (const auto& ev : m_eventQueue) {
        if (ev.type == InputEvent::Type::KeyPressed) {
            return true;
        }
    }
    return false;
}

bool InputManager::isAnyKeyJustReleased() const {
    if (m_inputsBlocked) return false;
    for (const auto& ev : m_eventQueue) {
        if (ev.type == InputEvent::Type::KeyReleased) {
            return true;
        }
    }
    return false;
}

bool InputManager::isAnyMouseJustPressed() const {
    if (m_inputsBlocked) return false;
    for (const auto& ev : m_eventQueue) {
        if (ev.type == InputEvent::Type::MousePressed) {
            return true;
        }
    }
    return false;
}

bool InputManager::isAnyMouseJustReleased() const {
    if (m_inputsBlocked) return false;
    for (const auto& ev : m_eventQueue) {
        if (ev.type == InputEvent::Type::MouseReleased) {
            return true;
        }
    }
    return false;
}

// =========================================================
// SOURIS
// =========================================================

bool InputManager::isMousePressed(sf::Mouse::Button button) const {
    if (m_inputsBlocked) return false;
    const auto physicalPrevious = m_previousMouse.find(button);
    const auto injectedPrevious = m_injectedMousePrevious.find(button);
    const bool curr = isMouseDown(button);
    const bool prev = (physicalPrevious != m_previousMouse.end() && physicalPrevious->second) ||
                      (injectedPrevious != m_injectedMousePrevious.end() && injectedPrevious->second);
    return curr && !prev;
}

bool InputManager::isMouseHeld(sf::Mouse::Button button) const {
    if (m_inputsBlocked) return false;
    const auto physicalPrevious = m_previousMouse.find(button);
    const auto injectedPrevious = m_injectedMousePrevious.find(button);
    const bool curr = isMouseDown(button);
    const bool prev = (physicalPrevious != m_previousMouse.end() && physicalPrevious->second) ||
                      (injectedPrevious != m_injectedMousePrevious.end() && injectedPrevious->second);
    return curr && prev;
}

bool InputManager::isMouseReleased(sf::Mouse::Button button) const {
    if (m_inputsBlocked) return false;
    const auto physicalPrevious = m_previousMouse.find(button);
    const auto injectedPrevious = m_injectedMousePrevious.find(button);
    const bool curr = isMouseDown(button);
    const bool prev = (physicalPrevious != m_previousMouse.end() && physicalPrevious->second) ||
                      (injectedPrevious != m_injectedMousePrevious.end() && injectedPrevious->second);
    return !curr && prev;
}

sf::Vector2i InputManager::getMousePosition() const {
    return {m_mouseX, m_mouseY};
}

sf::Vector2f InputManager::getMousePositionWorld(const sf::RenderWindow& window) const {
    return window.mapPixelToCoords(getMousePosition());
}

sf::Vector2f InputManager::getMouseDelta() const {
    if (m_inputsBlocked) return {0.f, 0.f};
    return m_mouseDelta;
}

void InputManager::resetMouseDelta() {
    m_mouseDelta = {0.f, 0.f};
    m_lastMouseX = m_mouseX;
    m_lastMouseY = m_mouseY;
}

// =========================================================
// SAISIE TEXTE
// =========================================================

void InputManager::startTextInput(size_t maxLength) {
    m_textActive = true;
    m_maxLength = maxLength;
    m_textInput.clear();
    m_textChanged = false;
}

void InputManager::stopTextInput() {
    m_textActive = false;
    m_textChanged = false;
}

void InputManager::clearText() {
    m_textInput.clear();
    m_textChanged = true;
}

void InputManager::setText(const std::string& text) {
    m_textInput = text.substr(0, utf8PrefixLength(text, m_maxLength));
    m_textChanged = true;
}

const std::string& InputManager::getText() const { return m_textInput; }
bool InputManager::textChanged() const { return m_textChanged; }
bool InputManager::isTextActive() const { return m_textActive; }

// =========================================================
// MANETTE - BOUTONS
// =========================================================

void InputManager::bindButton(const std::string& action, unsigned int button) {
    m_buttonBindings[action] = button;
}

const InputManager::GamepadState* InputManager::gamepadState(unsigned int id) const {
    if (id >= 8) return nullptr;
    if (m_replayMode == ReplayMode::Playing || m_replayMode == ReplayMode::Paused) {
        return &m_replayGamepads[id];
    }
    return &m_gamepads[id];
}

bool InputManager::gamepadActionButton(const std::string& action, unsigned int id,
                                       unsigned int& button) const {
    const auto mapping = m_customMappings.find(id);
    if (mapping != m_customMappings.end()) {
        const auto mappedAction = mapping->second.actions.find(action);
        if (mappedAction != mapping->second.actions.end()) {
            button = mappedAction->second;
            return true;
        }
    }

    const auto legacyBinding = m_buttonBindings.find(action);
    if (legacyBinding == m_buttonBindings.end()) return false;
    button = legacyBinding->second;
    return true;
}

float InputManager::mappedGamepadAxis(unsigned int id, GamepadAxis axis, bool previous) const {
    const auto axisIndex = static_cast<size_t>(axis);
    if (id >= 8 || axisIndex >= GamepadMapping{}.axes.size()) return 0.f;

    const GamepadMapping mapping = getGamepadMapping(id);
    const GamepadAxisMapping& axisMapping = mapping.axes[axisIndex];
    const auto sourceIndex = static_cast<size_t>(axisMapping.source);
    if (sourceIndex >= mapping.axes.size()) return 0.f;

    const bool replaying = m_replayMode == ReplayMode::Playing ||
                           m_replayMode == ReplayMode::Paused;
    const GamepadState* state = gamepadState(id);
    if (previous && replaying) {
        state = &m_previousReplayGamepads[id];
    }

    float value = 0.f;
    const auto& injected = m_injectedGamepads[id];
    const bool injectedAxis = !replaying && injected.axisSet[sourceIndex];
    if (injectedAxis) {
        value = previous ? injected.axisPrevious[sourceIndex]
                         : injected.axisCurrent[sourceIndex];
    } else if (!state) {
        return 0.f;
    } else if (previous && !replaying) {
        value = state->axisPrevious[sourceIndex];
    } else {
        switch (axisMapping.source) {
            case GamepadAxis::LeftX: value = state->axisLeft_X; break;
            case GamepadAxis::LeftY: value = state->axisLeft_Y; break;
            case GamepadAxis::RightX: value = state->axisRight_X; break;
            case GamepadAxis::RightY: value = state->axisRight_Y; break;
            case GamepadAxis::TriggerL: value = state->axisTriggerL; break;
            case GamepadAxis::TriggerR: value = state->axisTriggerR; break;
            case GamepadAxis::DpadX: value = state->dpadX; break;
            case GamepadAxis::DpadY: value = state->dpadY; break;
        }
    }

    return axisMapping.inverted ? -value : value;
}

void InputManager::setDeadzone(float d) {
    if (!std::isfinite(d)) {
        WIN_LOG_WARNING("Ignoring non-finite gamepad deadzone");
        return;
    }
    m_deadzone = std::clamp(d, 0.f, 99.f);
}

bool InputManager::isGamepadConnected(unsigned int id) const {
    const auto* gamepad = gamepadState(id);
    if (m_replayMode == ReplayMode::Playing || m_replayMode == ReplayMode::Paused) {
        return gamepad && gamepad->connected;
    }
    return (gamepad && gamepad->connected) ||
           (id < 8 && m_injectedGamepads[id].connected);
}

std::string InputManager::getGamepadName(unsigned int id) const {
    if (m_replayMode == ReplayMode::Playing || m_replayMode == ReplayMode::Paused) {
        const auto* gamepad = gamepadState(id);
        return gamepad && gamepad->connected ? "Replay gamepad" : "";
    }
    if (id < 8 && !m_gamepads[id].connected && m_injectedGamepads[id].connected) {
        return "Injected gamepad";
    }
    if (id >= 8 || !m_gamepads[id].connected) return "";
    return m_gamepads[id].name;
}

bool InputManager::rumbleGamepad(unsigned int id, uint16_t lowFrequency,
                                 uint16_t highFrequency, uint32_t durationMs) {
    if (id >= 8 || !m_gamepads[id].connected || !m_gamepads[id].sdlHandle) {
        return false;
    }
    if (!SDL_RumbleGamepad(m_gamepads[id].sdlHandle, lowFrequency,
                           highFrequency, durationMs)) {
        WIN_LOG_ERROR("Failed to rumble gamepad " + std::to_string(id) +
                      ": " + SDL_GetError());
        return false;
    }
    return true;
}

int InputManager::getConnectedGamepadsCount() const {
    int count = 0;
    for (unsigned int i = 0; i < 8; i++) {
        if (isGamepadConnected(i)) count++;
    }
    return count;
}

std::vector<int> InputManager::getConnectedGamepadIds() const {
    std::vector<int> ids;
    for (unsigned int i = 0; i < 8; i++) {
        if (isGamepadConnected(i)) ids.push_back(static_cast<int>(i));
    }
    return ids;
}

bool InputManager::isButtonPressed(unsigned int button, unsigned int id) const {
    if (m_inputsBlocked) return false;
    const auto* state = gamepadState(id);
    if (id >= 8) return false;
    bool physicalCurrent = false;
    bool physicalPrevious = false;
    if (state) {
        const auto current = state->buttonCurrent.find(button);
        const auto previous = state->buttonPrevious.find(button);
        physicalCurrent = current != state->buttonCurrent.end() && current->second;
        physicalPrevious = previous != state->buttonPrevious.end() && previous->second;
    }
    const auto injectedCurrent = m_injectedGamepads[id].buttonCurrent.find(button);
    const auto injectedPrevious = m_injectedGamepads[id].buttonPrevious.find(button);
    const bool curr = physicalCurrent ||
        (injectedCurrent != m_injectedGamepads[id].buttonCurrent.end() && injectedCurrent->second);
    const bool prev = physicalPrevious ||
        (injectedPrevious != m_injectedGamepads[id].buttonPrevious.end() && injectedPrevious->second);
    return curr && !prev;
}

bool InputManager::isButtonHeld(unsigned int button, unsigned int id) const {
    if (m_inputsBlocked) return false;
    const auto* state = gamepadState(id);
    if (id >= 8) return false;
    bool physicalCurrent = false;
    bool physicalPrevious = false;
    if (state) {
        const auto current = state->buttonCurrent.find(button);
        const auto previous = state->buttonPrevious.find(button);
        physicalCurrent = current != state->buttonCurrent.end() && current->second;
        physicalPrevious = previous != state->buttonPrevious.end() && previous->second;
    }
    const auto injectedCurrent = m_injectedGamepads[id].buttonCurrent.find(button);
    const auto injectedPrevious = m_injectedGamepads[id].buttonPrevious.find(button);
    const bool curr = physicalCurrent ||
        (injectedCurrent != m_injectedGamepads[id].buttonCurrent.end() && injectedCurrent->second);
    const bool prev = physicalPrevious ||
        (injectedPrevious != m_injectedGamepads[id].buttonPrevious.end() && injectedPrevious->second);
    return curr && prev;
}

bool InputManager::isButtonReleased(unsigned int button, unsigned int id) const {
    if (m_inputsBlocked) return false;
    const auto* state = gamepadState(id);
    if (id >= 8) return false;
    bool physicalCurrent = false;
    bool physicalPrevious = false;
    if (state) {
        const auto current = state->buttonCurrent.find(button);
        const auto previous = state->buttonPrevious.find(button);
        physicalCurrent = current != state->buttonCurrent.end() && current->second;
        physicalPrevious = previous != state->buttonPrevious.end() && previous->second;
    }
    const auto injectedCurrent = m_injectedGamepads[id].buttonCurrent.find(button);
    const auto injectedPrevious = m_injectedGamepads[id].buttonPrevious.find(button);
    const bool curr = physicalCurrent ||
        (injectedCurrent != m_injectedGamepads[id].buttonCurrent.end() && injectedCurrent->second);
    const bool prev = physicalPrevious ||
        (injectedPrevious != m_injectedGamepads[id].buttonPrevious.end() && injectedPrevious->second);
    return !curr && prev;
}

bool InputManager::isGamepadActionPressed(const std::string& action, unsigned int id) const {
    if (m_inputsBlocked) return false;
    unsigned int button = 0;
    return gamepadActionButton(action, id, button) && isButtonPressed(button, id);
}

bool InputManager::isGamepadActionHeld(const std::string& action, unsigned int id) const {
    if (m_inputsBlocked) return false;
    unsigned int button = 0;
    return gamepadActionButton(action, id, button) && isButtonHeld(button, id);
}

bool InputManager::isGamepadActionReleased(const std::string& action, unsigned int id) const {
    if (m_inputsBlocked) return false;
    unsigned int button = 0;
    return gamepadActionButton(action, id, button) && isButtonReleased(button, id);
}

// =========================================================
// MANETTE - AXES ANALOGIQUES
// =========================================================

float InputManager::getLeftX(unsigned int id) const {
    if (m_inputsBlocked) return 0.f;
    return mappedGamepadAxis(id, GamepadAxis::LeftX);
}

float InputManager::getLeftY(unsigned int id) const {
    if (m_inputsBlocked) return 0.f;
    return mappedGamepadAxis(id, GamepadAxis::LeftY);
}

float InputManager::getRightX(unsigned int id) const {
    if (m_inputsBlocked) return 0.f;
    return mappedGamepadAxis(id, GamepadAxis::RightX);
}

float InputManager::getRightY(unsigned int id) const {
    if (m_inputsBlocked) return 0.f;
    return mappedGamepadAxis(id, GamepadAxis::RightY);
}

float InputManager::getTriggerL(unsigned int id) const {
    if (m_inputsBlocked) return 0.f;
    return mappedGamepadAxis(id, GamepadAxis::TriggerL);
}

float InputManager::getTriggerR(unsigned int id) const {
    if (m_inputsBlocked) return 0.f;
    return mappedGamepadAxis(id, GamepadAxis::TriggerR);
}

sf::Vector2f InputManager::getLeftStick(unsigned int id) const {
    if (m_inputsBlocked) return {0.f, 0.f};
    if (id >= 8) return {0.f, 0.f};
    return applyRadialDeadzone(
        getLeftX(id), getLeftY(id), m_deadzone);
}

sf::Vector2f InputManager::getRightStick(unsigned int id) const {
    if (m_inputsBlocked) return {0.f, 0.f};
    if (id >= 8) return {0.f, 0.f};
    return applyRadialDeadzone(
        getRightX(id), getRightY(id), m_deadzone);
}

// =========================================================
// MANETTE - D-PAD
// =========================================================

float InputManager::getDpadX(unsigned int id) const {
    if (m_inputsBlocked) return 0.f;
    return mappedGamepadAxis(id, GamepadAxis::DpadX);
}

float InputManager::getDpadY(unsigned int id) const {
    if (m_inputsBlocked) return 0.f;
    return mappedGamepadAxis(id, GamepadAxis::DpadY);
}

// =========================================================
// MANETTE - DIRECTIONS SIMPLES
// =========================================================

bool InputManager::isGamepadLeft(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    return getDpadX(id) < -50.f || getLeftX(id) < -50.f;
}

bool InputManager::isGamepadRight(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    return getDpadX(id) > 50.f || getLeftX(id) > 50.f;
}

bool InputManager::isGamepadUp(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    return getDpadY(id) < -50.f || getLeftY(id) < -50.f;
}

bool InputManager::isGamepadDown(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    return getDpadY(id) > 50.f || getLeftY(id) > 50.f;
}

// =========================================================
// MANETTE - D-PAD PRESSED/HELD/RELEASED
// =========================================================

bool InputManager::isDpadLeftPressed(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadX) < -50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadX, true) < -50.f;
    return curr && !prev;
}

bool InputManager::isDpadLeftHeld(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadX) < -50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadX, true) < -50.f;
    return curr && prev;
}

bool InputManager::isDpadLeftReleased(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadX) < -50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadX, true) < -50.f;
    return !curr && prev;
}

bool InputManager::isDpadRightPressed(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadX) > 50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadX, true) > 50.f;
    return curr && !prev;
}

bool InputManager::isDpadRightHeld(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadX) > 50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadX, true) > 50.f;
    return curr && prev;
}

bool InputManager::isDpadRightReleased(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadX) > 50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadX, true) > 50.f;
    return !curr && prev;
}

bool InputManager::isDpadUpPressed(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadY) < -50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadY, true) < -50.f;
    return curr && !prev;
}

bool InputManager::isDpadUpHeld(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadY) < -50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadY, true) < -50.f;
    return curr && prev;
}

bool InputManager::isDpadUpReleased(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadY) < -50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadY, true) < -50.f;
    return !curr && prev;
}

bool InputManager::isDpadDownPressed(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadY) > 50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadY, true) > 50.f;
    return curr && !prev;
}

bool InputManager::isDpadDownHeld(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadY) > 50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadY, true) > 50.f;
    return curr && prev;
}

bool InputManager::isDpadDownReleased(unsigned int id) const {
    if (m_inputsBlocked) return false;
    if (!isGamepadConnected(id)) return false;
    bool curr = mappedGamepadAxis(id, GamepadAxis::DpadY) > 50.f;
    bool prev = mappedGamepadAxis(id, GamepadAxis::DpadY, true) > 50.f;
    return !curr && prev;
}

// =========================================================
// MANETTE - NOM DES BOUTONS (VERSION SDL3)
// =========================================================

std::string InputManager::getGamepadButtonName(unsigned int id, unsigned int button) const {
    if (id >= 8 || !m_gamepads[id].connected) return "Inconnu";

    auto b = static_cast<SDL_GamepadButton>(button);

    if (m_gamepads[id].isPlayStation) {
        switch (b) {
            case SDL_GAMEPAD_BUTTON_SOUTH: return "Croix";
            case SDL_GAMEPAD_BUTTON_EAST:  return "Rond";
            case SDL_GAMEPAD_BUTTON_WEST:  return "Carre";
            case SDL_GAMEPAD_BUTTON_NORTH: return "Triangle";
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  return "L1";
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "R1";
            case SDL_GAMEPAD_BUTTON_BACK:  return "Share";
            case SDL_GAMEPAD_BUTTON_START: return "Options";
            case SDL_GAMEPAD_BUTTON_LEFT_STICK:  return "L3";
            case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
            case SDL_GAMEPAD_BUTTON_GUIDE: return "PS";
            case SDL_GAMEPAD_BUTTON_TOUCHPAD: return "Touchpad";
            default: return "Btn " + std::to_string(button);
        }
    }
    else if (m_gamepads[id].isNintendo) {
        switch (b) {
            case SDL_GAMEPAD_BUTTON_SOUTH: return "B";
            case SDL_GAMEPAD_BUTTON_EAST:  return "A";
            case SDL_GAMEPAD_BUTTON_WEST:  return "Y";
            case SDL_GAMEPAD_BUTTON_NORTH: return "X";
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  return "L";
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "R";
            case SDL_GAMEPAD_BUTTON_BACK:  return "-";
            case SDL_GAMEPAD_BUTTON_START: return "+";
            case SDL_GAMEPAD_BUTTON_LEFT_STICK:  return "L3";
            case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
            case SDL_GAMEPAD_BUTTON_GUIDE: return "Home";
            case SDL_GAMEPAD_BUTTON_MISC1: return "Capture";
            default: return "Btn " + std::to_string(button);
        }
    }
    else {
        switch (b) {
            case SDL_GAMEPAD_BUTTON_SOUTH: return "A";
            case SDL_GAMEPAD_BUTTON_EAST:  return "B";
            case SDL_GAMEPAD_BUTTON_WEST:  return "X";
            case SDL_GAMEPAD_BUTTON_NORTH: return "Y";
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  return "LB";
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "RB";
            case SDL_GAMEPAD_BUTTON_BACK:  return "Back";
            case SDL_GAMEPAD_BUTTON_START: return "Start";
            case SDL_GAMEPAD_BUTTON_LEFT_STICK:  return "L3";
            case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "R3";
            case SDL_GAMEPAD_BUTTON_GUIDE: return "Guide";
            default: return "Btn " + std::to_string(button);
        }
    }
}

// =========================================================
// CALLBACKS
// =========================================================

void InputManager::setCallbacks(const InputCallbacks& callbacks) {
    m_callbacks = callbacks;
}

void InputManager::onAnyKey(std::function<void(const std::string&)> callback) {
    m_callbacks.onAnyKey = callback;
}

void InputManager::onComboTriggered(std::function<void(const std::string&)> callback) {
    m_callbacks.onComboTriggered = callback;
}

void InputManager::onGamepadConnection(std::function<void(int, bool)> callback) {
    m_callbacks.onGamepadConnected = [callback](int id) { callback(id, true); };
    m_callbacks.onGamepadDisconnected = [callback](int id) { callback(id, false); };
}

void InputManager::notifyCallbacks(const InputEvent& event) {
    switch (event.type) {
        case InputEvent::Type::KeyPressed:
            if (m_callbacks.onKeyPressed) m_callbacks.onKeyPressed(static_cast<sf::Keyboard::Key>(event.code));
            if (m_callbacks.onAnyKey) m_callbacks.onAnyKey(std::to_string(event.code));
            break;
        case InputEvent::Type::KeyReleased:
            if (m_callbacks.onKeyReleased) m_callbacks.onKeyReleased(static_cast<sf::Keyboard::Key>(event.code));
            break;
        case InputEvent::Type::MousePressed:
            if (m_callbacks.onMousePressed) m_callbacks.onMousePressed(static_cast<sf::Mouse::Button>(event.code));
            break;
        case InputEvent::Type::MouseReleased:
            if (m_callbacks.onMouseReleased) m_callbacks.onMouseReleased(static_cast<sf::Mouse::Button>(event.code));
            break;
        case InputEvent::Type::GamepadPressed:
            if (m_callbacks.onGamepadButtonPressed) m_callbacks.onGamepadButtonPressed(event.gamepadId, static_cast<unsigned int>(event.code));
            break;
        case InputEvent::Type::GamepadReleased:
            if (m_callbacks.onGamepadButtonReleased) m_callbacks.onGamepadButtonReleased(event.gamepadId, static_cast<unsigned int>(event.code));
            break;
        case InputEvent::Type::GamepadConnected:
            if (m_callbacks.onGamepadConnected) m_callbacks.onGamepadConnected(event.gamepadId);
            break;
        case InputEvent::Type::GamepadDisconnected:
            if (m_callbacks.onGamepadDisconnected) m_callbacks.onGamepadDisconnected(event.gamepadId);
            break;
    }
}

// =========================================================
// ANY INPUT
// =========================================================

bool InputManager::isAnyInputPressed() const {
    if (m_inputsBlocked) return false;
    return m_anyKeyPressed || m_anyMousePressed || m_anyGamepadPressed;
}

// =========================================================
// REPLAY SYSTEM
// =========================================================

void InputManager::updateRandomSeed() {
    m_replayRng.seed(m_initialRandomSeed + m_currentFrameNumber);
}

void InputManager::setRandomSeed(uint32_t seed) {
    m_initialRandomSeed = seed;
    updateRandomSeed();
}

void InputManager::startRecording(const ReplayMetadata& metadata) {
    if (m_replayMode == ReplayMode::Playing || m_replayMode == ReplayMode::Paused) {
        stopPlayback();
    } else if (m_replayMode == ReplayMode::Recording) {
        stopRecording();
    }

    m_replayMode = ReplayMode::Recording;
    m_recordedFrames.clear();
    m_replayMetadata = metadata;
    m_replayMetadata.startTime = std::chrono::system_clock::now();
    m_currentFrameNumber = 0;
    for (unsigned int id = 0; id < 8; ++id) {
        m_replayGamepads[id] = GamepadState{};
        m_previousReplayGamepads[id] = GamepadState{};
    }
    m_recordingStartTime = m_currentTime;
    m_initialRandomSeed = static_cast<uint32_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());

    WIN_LOG_INFO("Started recording replay");
}

void InputManager::stopRecording() {
    if (m_replayMode != ReplayMode::Recording) return;

    m_replayMode = ReplayMode::None;
    m_replayMetadata.totalFrames = m_currentFrameNumber;
    m_replayMetadata.totalDuration = m_currentTime - m_recordingStartTime;
    m_replayMetadata.inputCount = 0;
    for (const auto& frame : m_recordedFrames) {
        m_replayMetadata.inputCount += static_cast<uint32_t>(frame.inputs.size());
    }

    WIN_LOG_INFO("Stopped recording replay. Frames: " + std::to_string(m_currentFrameNumber));
}

void InputManager::recordCurrentFrame(float dt) {
    if (m_replayMode != ReplayMode::Recording) return;

    ReplayFrame frame;
    frame.frameNumber = m_currentFrameNumber;
    frame.deltaTime = dt;
    frame.randomSeed = m_initialRandomSeed + m_currentFrameNumber;

    for (const auto& pair : m_current) {
        if (pair.second) {
            TimedInput ti;
            ti.isKeyboard = true;
            ti.key = pair.first;
            ti.isPressed = true;
            ti.timestamp = m_currentTime;
            frame.inputs.push_back(ti);
        }
    }
    for (const auto& pair : m_injectedKeyCurrent) {
        const auto physical = m_current.find(pair.first);
        if (pair.second && (physical == m_current.end() || !physical->second)) {
            TimedInput ti;
            ti.isKeyboard = true;
            ti.key = pair.first;
            ti.isPressed = true;
            ti.timestamp = m_currentTime;
            frame.inputs.push_back(ti);
        }
    }

    for (const auto& btn : m_currentMouse) {
        if (btn.second) {
            TimedInput ti;
            ti.isMouse = true;
            ti.mouseButton = btn.first;
            ti.isPressed = true;
            ti.timestamp = m_currentTime;
            frame.inputs.push_back(ti);
        }
    }
    for (const auto& button : m_injectedMouseCurrent) {
        const auto physical = m_currentMouse.find(button.first);
        if (button.second && (physical == m_currentMouse.end() || !physical->second)) {
            TimedInput ti;
            ti.isMouse = true;
            ti.mouseButton = button.first;
            ti.isPressed = true;
            ti.timestamp = m_currentTime;
            frame.inputs.push_back(ti);
        }
    }

    for (unsigned int id = 0; id < 8; id++) {
        const auto& gamepad = m_gamepads[id];
        for (const auto& btn : gamepad.buttonCurrent) {
            if (btn.second) {
                TimedInput ti;
                ti.isGamepad = true;
                ti.gamepadButton = btn.first;
                ti.gamepadId = static_cast<int>(id);
                ti.isPressed = true;
                ti.timestamp = m_currentTime;
                frame.inputs.push_back(ti);
            }
        }
        for (const auto& button : m_injectedGamepads[id].buttonCurrent) {
            const auto physical = gamepad.buttonCurrent.find(button.first);
            if (button.second && (physical == gamepad.buttonCurrent.end() || !physical->second)) {
                TimedInput ti;
                ti.isGamepad = true;
                ti.gamepadButton = button.first;
                ti.gamepadId = static_cast<int>(id);
                ti.isPressed = true;
                ti.timestamp = m_currentTime;
                frame.inputs.push_back(ti);
            }
        }
        if (gamepad.connected || m_injectedGamepads[id].connected) {
            const float axes[] = {
                gamepad.axisLeft_X, gamepad.axisLeft_Y,
                gamepad.axisRight_X, gamepad.axisRight_Y,
                gamepad.axisTriggerL, gamepad.axisTriggerR,
                gamepad.dpadX, gamepad.dpadY
            };
            for (size_t axis = 0; axis < sizeof(axes) / sizeof(axes[0]); ++axis) {
                TimedInput ti;
                ti.isGamepadAxis = true;
                ti.gamepadAxis = static_cast<GamepadAxis>(axis);
                ti.gamepadId = static_cast<int>(id);
                ti.axisValue = m_injectedGamepads[id].axisSet[axis]
                    ? m_injectedGamepads[id].axisCurrent[axis] : axes[axis];
                ti.timestamp = m_currentTime;
                frame.inputs.push_back(ti);
            }
        }
    }

    frame.inputs.insert(frame.inputs.end(), m_frameInjectedInputs.begin(),
                        m_frameInjectedInputs.end());
    frame.events = m_eventQueue;
    m_recordedFrames.push_back(frame);

    if (m_callbacks.onFrameRecorded) {
        m_callbacks.onFrameRecorded(frame);
    }

    m_currentFrameNumber++;
}

bool InputManager::saveReplay(const std::string& filePath) {
    if (m_recordedFrames.empty()) {
        WIN_LOG_WARNING("No recorded frames to save");
        return false;
    }

    nlohmann::json j;
    j["metadata"] = m_replayMetadata.toJson();
    j["targetFrameTime"] = m_targetFrameTime;
    j["initialRandomSeed"] = m_initialRandomSeed;

    for (const auto& frame : m_recordedFrames) {
        j["frames"].push_back(frame.toJson());
    }

    std::ofstream file(filePath, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) {
        WIN_LOG_ERROR("Failed to save replay to: " + filePath);
        return false;
    }
    file << j.dump(4);
    file.flush();
    if (!file.good()) {
        WIN_LOG_ERROR("Failed while writing replay to: " + filePath);
        return false;
    }
    file.close();
    if (!file.good()) {
        WIN_LOG_ERROR("Failed while closing replay file: " + filePath);
        return false;
    }
    WIN_LOG_INFO("Replay saved to: " + filePath);
    return true;
}

bool InputManager::loadReplay(const std::string& filePath) {
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        WIN_LOG_ERROR("Failed to load replay from: " + filePath);
        return false;
    }

    std::ostringstream contents;
    contents << file.rdbuf();
    if (file.bad()) {
        WIN_LOG_ERROR("Failed while reading replay from: " + filePath);
        return false;
    }
    return loadReplayFromJsonString(contents.str());
}

void InputManager::startPlayback() {
    if (m_loadedReplay.empty()) {
        WIN_LOG_WARNING("No replay loaded to play");
        return;
    }

    if (m_replayMode == ReplayMode::Recording) {
        stopRecording();
    } else if (m_replayMode == ReplayMode::Playing || m_replayMode == ReplayMode::Paused) {
        stopPlayback();
    }

    m_replayMode = ReplayMode::Playing;
    m_currentFrameIndex = 0;
    m_frameAccumulator = 0.f;
    m_currentFrameNumber = 0;
    for (auto& key : m_current) key.second = false;
    for (auto& key : m_previous) key.second = false;
    for (auto& button : m_currentMouse) button.second = false;
    for (auto& button : m_previousMouse) button.second = false;
    clearInputBuffer();
    clearInjectedInputs();
    for (unsigned int id = 0; id < 8; ++id) {
        m_replayGamepads[id] = GamepadState{};
        m_previousReplayGamepads[id] = GamepadState{};
    }

    setRandomSeed(m_initialRandomSeed);

    if (m_onReplayStart) m_onReplayStart();
    WIN_LOG_INFO("Started replay playback");
}

void InputManager::pausePlayback() {
    if (m_replayMode == ReplayMode::Playing) {
        m_replayMode = ReplayMode::Paused;
        WIN_LOG_INFO("Replay paused");
    }
}

void InputManager::resumePlayback() {
    if (m_replayMode == ReplayMode::Paused) {
        m_replayMode = ReplayMode::Playing;
        WIN_LOG_INFO("Replay resumed");
    }
}

void InputManager::stopPlayback() {
    if (m_replayMode == ReplayMode::Playing || m_replayMode == ReplayMode::Paused) {
        m_replayMode = ReplayMode::None;
        if (m_onReplayEnd) m_onReplayEnd();
        WIN_LOG_INFO("Replay stopped");
    }
}

void InputManager::seekToFrame(uint32_t frame) {
    if (frame < m_loadedReplay.size()) {
        m_currentFrameIndex = frame;
        m_frameAccumulator = 0.f;
        m_currentFrameNumber = frame;
        WIN_LOG_DEBUG("Seek to frame: " + std::to_string(frame));
    }
}

void InputManager::seekToTime(float seconds) {
    if (!std::isfinite(seconds) || seconds < 0.f) return;
    float elapsed = 0.f;
    size_t frame = 0;
    while (frame < m_loadedReplay.size()) {
        const float frameTime = std::isfinite(m_loadedReplay[frame].deltaTime) &&
                                m_loadedReplay[frame].deltaTime > 0.f
            ? m_loadedReplay[frame].deltaTime
            : m_targetFrameTime;
        if (elapsed + frameTime > seconds) break;
        elapsed += frameTime;
        ++frame;
    }
    if (frame < m_loadedReplay.size()) {
        seekToFrame(static_cast<uint32_t>(frame));
    }
}

float InputManager::getReplayProgress() const {
    if (m_loadedReplay.empty()) return 0.f;
    return static_cast<float>(m_currentFrameIndex) / static_cast<float>(m_loadedReplay.size());
}

bool InputManager::exportReplayToJson(const std::string& filePath) {
    return saveReplay(filePath);
}

bool InputManager::importReplayFromJson(const std::string& filePath) {
    return loadReplay(filePath);
}

std::string InputManager::getReplayAsJson() const {
    nlohmann::json j;
    j["metadata"] = m_replayMetadata.toJson();
    j["targetFrameTime"] = m_targetFrameTime;
    j["initialRandomSeed"] = m_initialRandomSeed;

    for (const auto& frame : m_recordedFrames) {
        j["frames"].push_back(frame.toJson());
    }

    return j.dump(4);
}

bool InputManager::loadReplayFromJsonString(const std::string& jsonString) {
    try {
        nlohmann::json j = nlohmann::json::parse(jsonString);
        if (!j.is_object() ||
            (j.contains("frames") && !j["frames"].is_array()) ||
            (j.contains("metadata") && !j["metadata"].is_object())) {
            WIN_LOG_ERROR("Failed to parse replay JSON: expected an object with array frames");
            return false;
        }

        ReplayMetadata loadedMetadata = m_replayMetadata;
        if (j.contains("metadata")) {
            loadedMetadata = ReplayMetadata::fromJson(j["metadata"]);
        }

        const float loadedFrameTime = j.value("targetFrameTime", 1.f / 60.f);
        const float targetFrameTime = std::isfinite(loadedFrameTime) && loadedFrameTime > 0.f
            ? loadedFrameTime : 1.f / 60.f;
        const uint32_t initialRandomSeed = j.value("initialRandomSeed", 0u);
        std::vector<ReplayFrame> loadedFrames;

        if (j.contains("frames")) {
            for (const auto& frameJson : j["frames"]) {
                if (!frameJson.is_object()) {
                    WIN_LOG_ERROR("Failed to parse replay JSON: frame is not an object");
                    return false;
                }
                loadedFrames.push_back(ReplayFrame::fromJson(frameJson));
            }
        }

        m_loadedReplay = std::move(loadedFrames);
        m_replayMetadata = std::move(loadedMetadata);
        m_targetFrameTime = targetFrameTime;
        m_initialRandomSeed = initialRandomSeed;
        WIN_LOG_INFO("Replay loaded from JSON string: " + std::to_string(m_loadedReplay.size()) + " frames");
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to parse replay JSON: " + std::string(e.what()));
        return false;
    }
}

void InputManager::applyFrame(const ReplayFrame& frame) {
    m_previous = m_current;
    m_previousMouse = m_currentMouse;
    for (unsigned int id = 0; id < 8; id++) {
        m_previousReplayGamepads[id] = m_replayGamepads[id];
        m_replayGamepads[id] = GamepadState{};
        m_replayGamepads[id].buttonPrevious = m_previousReplayGamepads[id].buttonCurrent;
        m_replayGamepads[id].dpadXPrev = m_previousReplayGamepads[id].dpadX;
        m_replayGamepads[id].dpadYPrev = m_previousReplayGamepads[id].dpadY;
    }

    for (auto& pair : m_current) {
        pair.second = false;
    }
    for (auto& pair : m_currentMouse) {
        pair.second = false;
    }
    for (const auto& input : frame.inputs) {
        if (input.isKeyboard) {
            m_current[input.key] = input.isPressed;
        } else if (input.isMouse) {
            m_currentMouse[input.mouseButton] = input.isPressed;
        } else if (input.isMouseWheel && std::isfinite(input.wheelDelta)) {
            addToBuffer(input);
        } else if (input.isDirection && input.direction != Direction8Way::Neutral) {
            addToBuffer(input);
        } else if (input.gamepadId >= 0 && input.gamepadId < 8 &&
                   input.isGamepadAxis &&
                   static_cast<unsigned int>(input.gamepadAxis) <=
                       static_cast<unsigned int>(GamepadAxis::DpadY) &&
                   std::isfinite(input.axisValue)) {
            auto& gamepad = m_replayGamepads[input.gamepadId];
            gamepad.connected = true;
            switch (input.gamepadAxis) {
                case GamepadAxis::LeftX: gamepad.axisLeft_X = input.axisValue; break;
                case GamepadAxis::LeftY: gamepad.axisLeft_Y = input.axisValue; break;
                case GamepadAxis::RightX: gamepad.axisRight_X = input.axisValue; break;
                case GamepadAxis::RightY: gamepad.axisRight_Y = input.axisValue; break;
                case GamepadAxis::TriggerL: gamepad.axisTriggerL = input.axisValue; break;
                case GamepadAxis::TriggerR: gamepad.axisTriggerR = input.axisValue; break;
                case GamepadAxis::DpadX: gamepad.dpadX = input.axisValue; break;
                case GamepadAxis::DpadY: gamepad.dpadY = input.axisValue; break;
            }
        } else if (input.isGamepad && input.gamepadId >= 0 && input.gamepadId < 8) {
            auto& gamepad = m_replayGamepads[input.gamepadId];
            gamepad.connected = true;
            gamepad.buttonCurrent[input.gamepadButton] = input.isPressed;
        }
    }

    for (const auto& event : frame.events) {
        m_eventQueue.push_back(event);
        notifyCallbacks(event);

        TimedInput input;
        input.timestamp = m_currentTime;
        switch (event.type) {
            case InputEvent::Type::KeyPressed:
            case InputEvent::Type::KeyReleased:
                input.isKeyboard = true;
                input.key = static_cast<sf::Keyboard::Key>(event.code);
                input.isPressed = event.type == InputEvent::Type::KeyPressed;
                addToBuffer(input);
                break;
            case InputEvent::Type::MousePressed:
            case InputEvent::Type::MouseReleased:
                input.isMouse = true;
                input.mouseButton = static_cast<sf::Mouse::Button>(event.code);
                input.isPressed = event.type == InputEvent::Type::MousePressed;
                addToBuffer(input);
                break;
            case InputEvent::Type::GamepadPressed:
            case InputEvent::Type::GamepadReleased:
                input.isGamepad = true;
                input.gamepadButton = static_cast<unsigned int>(event.code);
                input.gamepadId = event.gamepadId;
                input.isPressed = event.type == InputEvent::Type::GamepadPressed;
                addToBuffer(input);
                break;
            case InputEvent::Type::MouseWheelScrolled:
                input.isMouseWheel = true;
                input.mouseWheel = static_cast<sf::Mouse::Wheel>(event.code);
                input.wheelDelta = event.value;
                input.isPressed = true;
                addToBuffer(input);
                break;
            default:
                break;
        }
    }

    m_initialRandomSeed = frame.randomSeed - m_currentFrameNumber;
    updateRandomSeed();

    if (m_callbacks.onFramePlayed) {
        m_callbacks.onFramePlayed(frame);
    }
}

void InputManager::updateReplay(float dt) {
    if (m_replayMode != ReplayMode::Playing) return;
    m_previous = m_current;
    m_previousMouse = m_currentMouse;
    for (unsigned int id = 0; id < 8; ++id) {
        m_previousReplayGamepads[id] = m_replayGamepads[id];
        m_replayGamepads[id].buttonPrevious = m_replayGamepads[id].buttonCurrent;
        m_replayGamepads[id].dpadXPrev = m_replayGamepads[id].dpadX;
        m_replayGamepads[id].dpadYPrev = m_replayGamepads[id].dpadY;
    }
    if (m_currentFrameIndex >= m_loadedReplay.size()) {
        stopPlayback();
        return;
    }

    m_frameAccumulator += dt;

    while (m_currentFrameIndex < m_loadedReplay.size()) {
        const float frameTime = std::isfinite(m_loadedReplay[m_currentFrameIndex].deltaTime) &&
                                m_loadedReplay[m_currentFrameIndex].deltaTime > 0.f
            ? m_loadedReplay[m_currentFrameIndex].deltaTime
            : m_targetFrameTime;
        if (m_frameAccumulator < frameTime) break;
        applyFrame(m_loadedReplay[m_currentFrameIndex]);
        m_currentFrameIndex++;
        m_currentFrameNumber++;
        m_frameAccumulator -= frameTime;

        if (m_onReplayProgress) {
            m_onReplayProgress(static_cast<uint32_t>(m_currentFrameIndex),
                               static_cast<uint32_t>(m_loadedReplay.size()));
        }
    }
}

// =========================================================
// INI SUPPORT
// =========================================================

bool InputManager::saveBindingsToIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (!loadIniForUpdate(filePath, ini)) return false;
    ini.Delete("Bindings", nullptr, true);

    for (const auto& binding : m_bindings) {
        ini.SetLongValue("Bindings", binding.first.c_str(), static_cast<int>(binding.second));
    }
    writeDirectionBinding(ini, m_directionBinding);

    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool InputManager::loadBindingsFromIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();

    if (ini.LoadFile(filePath.c_str()) < 0) {
        WIN_LOG_ERROR("Failed to load bindings from INI: " + filePath);
        return false;
    }

    CSimpleIniA::TNamesDepend keys;
    ini.GetAllKeys("Bindings", keys);

    for (const auto& key : keys) {
        std::string action = key.pItem;
        int keyCode = static_cast<int>(ini.GetLongValue("Bindings", action.c_str(), -1));
        if (keyCode >= 0 && keyCode < sf::Keyboard::KeyCount) {
            m_bindings[action] = static_cast<sf::Keyboard::Key>(keyCode);
        }
    }
    DirectionBinding direction = m_directionBinding;
    if (readDirectionBinding(ini, direction)) {
        setDirectionBinding(direction);
    }

    WIN_LOG_INFO("Bindings loaded from INI: " + filePath);
    return true;
}

bool InputManager::saveCombosToIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (!loadIniForUpdate(filePath, ini)) return false;
    clearIniSectionsWithPrefix(ini, "Combo_");
    ini.Delete("Combos", nullptr, true);

    int comboIndex = 0;
    for (const auto& pair : m_combos) {
        std::string section = "Combo_" + std::to_string(comboIndex);
        ini.SetValue(section.c_str(), "id", pair.second.id.c_str());
        ini.SetValue(section.c_str(), "name", pair.second.name.c_str());
        ini.SetLongValue(section.c_str(), "priority", pair.second.priority);
        ini.SetBoolValue(section.c_str(), "cancelable", pair.second.cancelable);
        ini.SetBoolValue(section.c_str(), "once", pair.second.once);
        ini.SetDoubleValue(section.c_str(), "maxTotalTime", pair.second.maxTotalTime);

        for (size_t i = 0; i < pair.second.requiredTags.size(); i++) {
            ini.SetValue((section + "_tag_" + std::to_string(i)).c_str(), "tag", pair.second.requiredTags[i].c_str());
        }

        for (size_t i = 0; i < pair.second.sequence.size(); i++) {
            pair.second.sequence[i].toIni(ini, section, static_cast<int>(i));
        }
        comboIndex++;
    }
    ini.SetLongValue("Combos", "count", comboIndex);

    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool InputManager::loadCombosFromIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();

    if (ini.LoadFile(filePath.c_str()) < 0) {
        WIN_LOG_ERROR("Failed to load combos from INI: " + filePath);
        return false;
    }

    int comboCount = static_cast<int>(ini.GetLongValue("Combos", "count", 0));
    for (int i = 0; i < comboCount; i++) {
        std::string section = "Combo_" + std::to_string(i);
        Combo combo;
        combo.id = ini.GetValue(section.c_str(), "id", "");
        combo.name = ini.GetValue(section.c_str(), "name", "");
        combo.priority = static_cast<int>(ini.GetLongValue(section.c_str(), "priority", 0));
        combo.cancelable = ini.GetBoolValue(section.c_str(), "cancelable", true);
        combo.once = ini.GetBoolValue(section.c_str(), "once", true);
        combo.maxTotalTime = static_cast<float>(ini.GetDoubleValue(section.c_str(), "maxTotalTime", 1.0));

        int tagIdx = 0;
        while (true) {
            std::string tagSection = section + "_tag_" + std::to_string(tagIdx);
            const char* tag = ini.GetValue(tagSection.c_str(), "tag", nullptr);
            if (tag == nullptr) break;
            combo.requiredTags.push_back(tag);
            tagIdx++;
        }

        int elemIdx = 0;
        while (true) {
            std::string elemSection = section + "_elem_" + std::to_string(elemIdx);
            const char* typeVal = ini.GetValue(elemSection.c_str(), "type", nullptr);
            if (typeVal == nullptr) break;

            combo.sequence.push_back(ComboElement::fromIni(ini, section, elemIdx));
            elemIdx++;
        }

        if (!combo.id.empty()) {
            const auto existing = m_combos.find(combo.id);
            if (existing != m_combos.end()) {
                combo.onTrigger = existing->second.onTrigger;
                combo.onProgress = existing->second.onProgress;
            }
            addCombo(combo);
        }
    }

    WIN_LOG_INFO("Combos loaded from INI: " + filePath);
    return true;
}

bool InputManager::saveReplayToIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (!loadIniForUpdate(filePath, ini)) return false;
    clearIniSectionsWithPrefix(ini, "ReplayFrame_");
    ini.Delete("ReplayMetadata", nullptr, true);
    ini.Delete("ReplayConfig", nullptr, true);
    ini.Delete("ReplayFrames", nullptr, true);

    ini.SetValue("ReplayMetadata", "gameVersion", m_replayMetadata.gameVersion.c_str());
    ini.SetValue("ReplayMetadata", "sceneName", m_replayMetadata.sceneName.c_str());
    ini.SetDoubleValue("ReplayMetadata", "totalDuration", m_replayMetadata.totalDuration);
    ini.SetLongValue("ReplayMetadata", "totalFrames", m_replayMetadata.totalFrames);
    ini.SetLongValue("ReplayMetadata", "inputCount", m_replayMetadata.inputCount);
    ini.SetValue("ReplayMetadata", "playerName", m_replayMetadata.playerName.c_str());
    ini.SetLongValue("ReplayMetadata", "playerLevel", m_replayMetadata.playerLevel);

    ini.SetDoubleValue("ReplayConfig", "targetFrameTime", m_targetFrameTime);
    ini.SetLongValue("ReplayConfig", "initialRandomSeed", m_initialRandomSeed);

    for (size_t i = 0; i < m_recordedFrames.size(); i++) {
        std::string prefix = "ReplayFrame_" + std::to_string(i);
        ini.SetValue(prefix.c_str(), "frameNumber", std::to_string(m_recordedFrames[i].frameNumber).c_str());
        ini.SetDoubleValue(prefix.c_str(), "deltaTime", m_recordedFrames[i].deltaTime);
        ini.SetValue(prefix.c_str(), "randomSeed", std::to_string(m_recordedFrames[i].randomSeed).c_str());

        for (size_t j = 0; j < m_recordedFrames[i].inputs.size(); j++) {
            std::string inputPrefix = prefix + "_input_" + std::to_string(j);
            ini.SetLongValue(inputPrefix.c_str(), "key", static_cast<int>(m_recordedFrames[i].inputs[j].key));
            ini.SetLongValue(inputPrefix.c_str(), "mouseButton", static_cast<int>(m_recordedFrames[i].inputs[j].mouseButton));
            ini.SetLongValue(inputPrefix.c_str(), "gamepadButton", m_recordedFrames[i].inputs[j].gamepadButton);
            ini.SetLongValue(inputPrefix.c_str(), "gamepadId", m_recordedFrames[i].inputs[j].gamepadId);
            ini.SetLongValue(inputPrefix.c_str(), "gamepadAxis",
                             static_cast<long>(m_recordedFrames[i].inputs[j].gamepadAxis));
            ini.SetDoubleValue(inputPrefix.c_str(), "axisValue", m_recordedFrames[i].inputs[j].axisValue);
            ini.SetDoubleValue(inputPrefix.c_str(), "timestamp", m_recordedFrames[i].inputs[j].timestamp);
            ini.SetBoolValue(inputPrefix.c_str(), "isKeyboard", m_recordedFrames[i].inputs[j].isKeyboard);
            ini.SetBoolValue(inputPrefix.c_str(), "isMouse", m_recordedFrames[i].inputs[j].isMouse);
            ini.SetBoolValue(inputPrefix.c_str(), "isGamepad", m_recordedFrames[i].inputs[j].isGamepad);
            ini.SetBoolValue(inputPrefix.c_str(), "isGamepadAxis", m_recordedFrames[i].inputs[j].isGamepadAxis);
            ini.SetBoolValue(inputPrefix.c_str(), "isDirection", m_recordedFrames[i].inputs[j].isDirection);
            ini.SetLongValue(inputPrefix.c_str(), "direction",
                             static_cast<long>(m_recordedFrames[i].inputs[j].direction));
            ini.SetValue(inputPrefix.c_str(), "seqId",
                         std::to_string(m_recordedFrames[i].inputs[j].seqId).c_str());
            ini.SetBoolValue(inputPrefix.c_str(), "isPressed", m_recordedFrames[i].inputs[j].isPressed);
        }
        ini.SetLongValue(prefix.c_str(), "eventCount",
                         static_cast<long>(m_recordedFrames[i].events.size()));
        for (size_t j = 0; j < m_recordedFrames[i].events.size(); ++j) {
            m_recordedFrames[i].events[j].toIni(ini, prefix, static_cast<int>(j));
        }
    }
    ini.SetLongValue("ReplayFrames", "count", static_cast<int>(m_recordedFrames.size()));

    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool InputManager::loadReplayFromIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();

    if (ini.LoadFile(filePath.c_str()) < 0) {
        WIN_LOG_ERROR("Failed to load replay from INI: " + filePath);
        return false;
    }

    m_loadedReplay.clear();

    m_replayMetadata.gameVersion = ini.GetValue("ReplayMetadata", "gameVersion", "");
    m_replayMetadata.sceneName = ini.GetValue("ReplayMetadata", "sceneName", "");
    m_replayMetadata.totalDuration = static_cast<float>(ini.GetDoubleValue("ReplayMetadata", "totalDuration", 0.0));
    m_replayMetadata.totalFrames = static_cast<uint32_t>(ini.GetLongValue("ReplayMetadata", "totalFrames", 0));
    m_replayMetadata.inputCount = static_cast<uint32_t>(ini.GetLongValue("ReplayMetadata", "inputCount", 0));
    m_replayMetadata.playerName = ini.GetValue("ReplayMetadata", "playerName", "");
    m_replayMetadata.playerLevel = static_cast<int>(ini.GetLongValue("ReplayMetadata", "playerLevel", 1));

    const float loadedFrameTime =
        static_cast<float>(ini.GetDoubleValue("ReplayConfig", "targetFrameTime", 1.0 / 60.0));
    m_targetFrameTime = std::isfinite(loadedFrameTime) && loadedFrameTime > 0.f
        ? loadedFrameTime : 1.f / 60.f;
    m_initialRandomSeed = static_cast<uint32_t>(ini.GetLongValue("ReplayConfig", "initialRandomSeed", 0));

    int frameCount = static_cast<int>(ini.GetLongValue("ReplayFrames", "count", 0));
    for (int i = 0; i < frameCount; i++) {
        std::string prefix = "ReplayFrame_" + std::to_string(i);
        ReplayFrame frame;
        frame.frameNumber = static_cast<uint32_t>(
            std::strtoul(ini.GetValue(prefix.c_str(), "frameNumber", "0"), nullptr, 10));
        frame.deltaTime = static_cast<float>(ini.GetDoubleValue(prefix.c_str(), "deltaTime", 0.0));
        frame.randomSeed = static_cast<uint32_t>(
            std::strtoul(ini.GetValue(prefix.c_str(), "randomSeed", "0"), nullptr, 10));

        int inputIdx = 0;
        while (true) {
            std::string inputPrefix = prefix + "_input_" + std::to_string(inputIdx);
            const char* val = ini.GetValue(inputPrefix.c_str(), "key", nullptr);
            if (val == nullptr) break;

            TimedInput ti;
            ti.key = static_cast<sf::Keyboard::Key>(ini.GetLongValue(inputPrefix.c_str(), "key", -1));
            ti.mouseButton = static_cast<sf::Mouse::Button>(ini.GetLongValue(inputPrefix.c_str(), "mouseButton", 0));
            ti.gamepadButton = static_cast<unsigned int>(ini.GetLongValue(inputPrefix.c_str(), "gamepadButton", 0));
            ti.gamepadId = static_cast<int>(ini.GetLongValue(inputPrefix.c_str(), "gamepadId", 0));
            ti.gamepadAxis = static_cast<GamepadAxis>(
                ini.GetLongValue(inputPrefix.c_str(), "gamepadAxis", 0));
            ti.axisValue = static_cast<float>(ini.GetDoubleValue(inputPrefix.c_str(), "axisValue", 0.0));
            ti.timestamp = static_cast<float>(ini.GetDoubleValue(inputPrefix.c_str(), "timestamp", 0.0));
            ti.isKeyboard = ini.GetBoolValue(inputPrefix.c_str(), "isKeyboard", false);
            ti.isMouse = ini.GetBoolValue(inputPrefix.c_str(), "isMouse", false);
            ti.isGamepad = ini.GetBoolValue(inputPrefix.c_str(), "isGamepad", false);
            ti.isGamepadAxis = ini.GetBoolValue(inputPrefix.c_str(), "isGamepadAxis", false);
            ti.isDirection = ini.GetBoolValue(inputPrefix.c_str(), "isDirection", false);
            ti.direction = static_cast<Direction8Way>(
                ini.GetLongValue(inputPrefix.c_str(), "direction", 0));
            ti.seqId = std::strtoull(ini.GetValue(inputPrefix.c_str(), "seqId", "0"), nullptr, 10);
            ti.isPressed = ini.GetBoolValue(inputPrefix.c_str(), "isPressed", false);
            frame.inputs.push_back(ti);
            inputIdx++;
        }

        const long eventCount = ini.GetLongValue(prefix.c_str(), "eventCount", 0);
        for (long eventIndex = 0; eventIndex < eventCount; ++eventIndex) {
            frame.events.push_back(InputEvent::fromIni(
                ini, prefix, static_cast<int>(eventIndex)));
        }
        m_loadedReplay.push_back(frame);
    }

    WIN_LOG_INFO("Replay loaded from INI: " + filePath);
    return true;
}

bool InputManager::saveShortcutsToIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (!loadIniForUpdate(filePath, ini)) return false;
    ini.Delete("Shortcuts", nullptr, true);

    for (const auto& pair : m_shortcuts) {
        ini.SetLongValue("Shortcuts", std::to_string(static_cast<int>(pair.first)).c_str(), 1);
    }

    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool InputManager::loadShortcutsFromIni(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();

    if (ini.LoadFile(filePath.c_str()) < 0) {
        WIN_LOG_ERROR("Failed to load shortcuts from INI: " + filePath);
        return false;
    }

    CSimpleIniA::TNamesDepend keys;
    ini.GetAllKeys("Shortcuts", keys);

    for (const auto& key : keys) {
        unsigned int shortcutValue = 0;
        if (!parseUnsignedId(key.pItem, shortcutValue) ||
            shortcutValue > static_cast<unsigned int>(KeyShortcut::PageDown)) {
            WIN_LOG_WARNING(std::string("Ignoring invalid shortcut value: ") + key.pItem);
            continue;
        }
        if (ini.GetLongValue("Shortcuts", key.pItem, 0) == 1) {
            WIN_LOG_DEBUG("Shortcut loaded: " + std::to_string(shortcutValue));
        }
    }

    return true;
}

void InputManager::toIni(CSimpleIniA& ini) const {
    writeDirectionBinding(ini, m_directionBinding);
    for (const auto& binding : m_bindings) {
        ini.SetLongValue("Bindings", binding.first.c_str(), static_cast<int>(binding.second));
    }

    for (const auto& binding : m_buttonBindings) {
        ini.SetLongValue("ButtonBindings", binding.first.c_str(), binding.second);
    }

    int comboIndex = 0;
    for (const auto& pair : m_combos) {
        std::string section = "Combo_" + std::to_string(comboIndex);
        ini.SetValue(section.c_str(), "id", pair.second.id.c_str());
        ini.SetValue(section.c_str(), "name", pair.second.name.c_str());
        ini.SetLongValue(section.c_str(), "priority", pair.second.priority);
        ini.SetBoolValue(section.c_str(), "cancelable", pair.second.cancelable);
        ini.SetBoolValue(section.c_str(), "once", pair.second.once);
        ini.SetDoubleValue(section.c_str(), "maxTotalTime", pair.second.maxTotalTime);

        for (size_t i = 0; i < pair.second.requiredTags.size(); i++) {
            ini.SetValue((section + "_tag_" + std::to_string(i)).c_str(), "tag", pair.second.requiredTags[i].c_str());
        }

        for (size_t i = 0; i < pair.second.sequence.size(); i++) {
            pair.second.sequence[i].toIni(ini, section, static_cast<int>(i));
        }
        comboIndex++;
    }
    ini.SetLongValue("Combos", "count", comboIndex);

    for (size_t i = 0; i < m_playerTags.size(); i++) {
        ini.SetValue("PlayerTags", ("tag_" + std::to_string(i)).c_str(), m_playerTags[i].c_str());
    }
    ini.SetLongValue("PlayerTags", "count", static_cast<int>(m_playerTags.size()));
}

void InputManager::fromIni(CSimpleIniA& ini) {
    DirectionBinding direction = m_directionBinding;
    if (readDirectionBinding(ini, direction)) {
        setDirectionBinding(direction);
    }
    CSimpleIniA::TNamesDepend keys;
    ini.GetAllKeys("Bindings", keys);
    for (const auto& key : keys) {
        std::string action = key.pItem;
        int keyCode = static_cast<int>(ini.GetLongValue("Bindings", action.c_str(), -1));
        if (keyCode >= 0 && keyCode < sf::Keyboard::KeyCount) {
            m_bindings[action] = static_cast<sf::Keyboard::Key>(keyCode);
        }
    }

    keys.clear();
    ini.GetAllKeys("ButtonBindings", keys);
    for (const auto& key : keys) {
        std::string action = key.pItem;
        long button = ini.GetLongValue("ButtonBindings", action.c_str(), -1);
        if (button >= 0) {
            m_buttonBindings[action] = static_cast<unsigned int>(button);
        }
    }

    int comboCount = static_cast<int>(ini.GetLongValue("Combos", "count", 0));
    for (int i = 0; i < comboCount; i++) {
        std::string section = "Combo_" + std::to_string(i);
        Combo combo;
        combo.id = ini.GetValue(section.c_str(), "id", "");
        combo.name = ini.GetValue(section.c_str(), "name", "");
        combo.priority = static_cast<int>(ini.GetLongValue(section.c_str(), "priority", 0));
        combo.cancelable = ini.GetBoolValue(section.c_str(), "cancelable", true);
        combo.once = ini.GetBoolValue(section.c_str(), "once", true);
        combo.maxTotalTime = static_cast<float>(ini.GetDoubleValue(section.c_str(), "maxTotalTime", 1.0));

        int tagIdx = 0;
        while (true) {
            std::string tagSection = section + "_tag_" + std::to_string(tagIdx);
            const char* tag = ini.GetValue(tagSection.c_str(), "tag", nullptr);
            if (tag == nullptr) break;
            combo.requiredTags.push_back(tag);
            tagIdx++;
        }

        int elemIdx = 0;
        while (true) {
            std::string elemSection = section + "_elem_" + std::to_string(elemIdx);
            const char* typeVal = ini.GetValue(elemSection.c_str(), "type", nullptr);
            if (typeVal == nullptr) break;

            combo.sequence.push_back(ComboElement::fromIni(ini, section, elemIdx));
            elemIdx++;
        }

        if (!combo.id.empty()) {
            const auto existing = m_combos.find(combo.id);
            if (existing != m_combos.end()) {
                combo.onTrigger = existing->second.onTrigger;
                combo.onProgress = existing->second.onProgress;
            }
            addCombo(combo);
        }
    }

    int tagCount = static_cast<int>(ini.GetLongValue("PlayerTags", "count", 0));
    for (int i = 0; i < tagCount; i++) {
        std::string key = "tag_" + std::to_string(i);
        const char* tag = ini.GetValue("PlayerTags", key.c_str(), nullptr);
        if (tag && !hasPlayerTag(tag)) {
            m_playerTags.push_back(tag);
        }
    }
}

// =========================================================
// GAMEPAD REMAPPING
// =========================================================

bool InputManager::saveGamepadMappings(const std::string& filePath) const {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (!loadIniForUpdate(filePath, ini)) return false;
    clearIniSectionsWithPrefix(ini, "Gamepad_");
    ini.Delete("Global", nullptr, true);

    for (const auto& pair : m_customMappings) {
        std::string section = "Gamepad_" + std::to_string(pair.first);
        const GamepadMapping& mapping = pair.second;

        ini.SetValue(section.c_str(), "name", mapping.name.c_str());
        ini.SetValue(section.c_str(), "gamepadId", mapping.gamepadId.c_str());

        for (size_t axis = 0; axis < mapping.axes.size(); ++axis) {
            const std::string baseKey = "axis_" + std::to_string(axis);
            ini.SetLongValue(section.c_str(), (baseKey + "_source").c_str(),
                             static_cast<long>(mapping.axes[axis].source));
            ini.SetBoolValue(section.c_str(), (baseKey + "_inverted").c_str(),
                             mapping.axes[axis].inverted);
        }

        for (const auto& action : mapping.actions) {
            ini.SetLongValue(section.c_str(), action.first.c_str(), action.second);
        }
    }

    ini.SetLongValue("Global", "count", static_cast<int>(m_customMappings.size()));

    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool InputManager::loadGamepadMappings(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();

    if (ini.LoadFile(filePath.c_str()) < 0) {
        WIN_LOG_ERROR("Failed to load gamepad mappings from: " + filePath);
        return false;
    }

    std::unordered_map<unsigned int, GamepadMapping> mappings;
    CSimpleIniA::TNamesDepend sections;
    ini.GetAllSections(sections);
    for (const auto& sectionName : sections) {
        const std::string section = sectionName.pItem;
        constexpr char prefix[] = "Gamepad_";
        if (section.compare(0, sizeof(prefix) - 1, prefix) != 0) continue;

        unsigned int id = 0;
        if (!parseUnsignedId(section.substr(sizeof(prefix) - 1), id)) continue;

        GamepadMapping mapping;
        mapping.name = ini.GetValue(section.c_str(), "name", "");
        mapping.gamepadId = ini.GetValue(section.c_str(), "gamepadId", "");

        for (size_t axis = 0; axis < mapping.axes.size(); ++axis) {
            const std::string baseKey = "axis_" + std::to_string(axis);
            const long source = ini.GetLongValue(
                section.c_str(), (baseKey + "_source").c_str(), static_cast<long>(axis));
            if (source >= 0 && static_cast<size_t>(source) < mapping.axes.size()) {
                mapping.axes[axis].source = static_cast<GamepadAxis>(source);
            }
            mapping.axes[axis].inverted = ini.GetBoolValue(
                section.c_str(), (baseKey + "_inverted").c_str(), false);
        }

        CSimpleIniA::TNamesDepend keys;
        ini.GetAllKeys(section.c_str(), keys);

        for (const auto& key : keys) {
            std::string action = key.pItem;
            bool isAxisSetting = false;
            for (size_t axis = 0; axis < mapping.axes.size(); ++axis) {
                const std::string baseKey = "axis_" + std::to_string(axis);
                if (action == baseKey + "_source" || action == baseKey + "_inverted") {
                    isAxisSetting = true;
                    break;
                }
            }
            if (action != "name" && action != "gamepadId" && !isAxisSetting) {
                unsigned int button = static_cast<unsigned int>(
                    ini.GetLongValue(section.c_str(), action.c_str(), 0));
                mapping.actions[action] = button;
            }
        }

        mappings[id] = std::move(mapping);
    }

    m_customMappings = std::move(mappings);
    WIN_LOG_INFO("Gamepad mappings loaded from: " + filePath);
    return true;
}

void InputManager::setGamepadMapping(unsigned int id, const GamepadMapping& mapping) {
    GamepadMapping validated = mapping;
    for (size_t axis = 0; axis < validated.axes.size(); ++axis) {
        const auto source = static_cast<size_t>(validated.axes[axis].source);
        if (source >= validated.axes.size()) {
            validated.axes[axis].source = static_cast<GamepadAxis>(axis);
        }
    }
    m_customMappings[id] = std::move(validated);
}

GamepadMapping InputManager::getGamepadMapping(unsigned int id) const {
    auto it = m_customMappings.find(id);
    return it != m_customMappings.end() ? it->second : getGenericMapping();
}

void InputManager::bindGamepadAction(unsigned int id, const std::string& action,
                                     unsigned int button) {
    if (action.empty()) return;
    auto mapping = m_customMappings.find(id);
    if (mapping == m_customMappings.end()) {
        GamepadMapping custom = getGenericMapping();
        custom.name = "Custom";
        custom.gamepadId = "custom";
        mapping = m_customMappings.emplace(id, std::move(custom)).first;
    }
    mapping->second.actions[action] = button;
}

void InputManager::setGamepadAxisMapping(unsigned int id, GamepadAxis target,
                                         GamepadAxis source, bool inverted) {
    const auto targetIndex = static_cast<size_t>(target);
    const auto sourceIndex = static_cast<size_t>(source);
    if (targetIndex >= GamepadMapping{}.axes.size() ||
        sourceIndex >= GamepadMapping{}.axes.size()) {
        return;
    }

    auto mapping = m_customMappings.find(id);
    if (mapping == m_customMappings.end()) {
        GamepadMapping custom = getGenericMapping();
        custom.name = "Custom";
        custom.gamepadId = "custom";
        mapping = m_customMappings.emplace(id, std::move(custom)).first;
    }
    mapping->second.axes[targetIndex] = {source, inverted};
}

void InputManager::clearGamepadMapping(unsigned int id) {
    m_customMappings.erase(id);
}

GamepadMapping InputManager::getDefaultMapping(const std::string& gamepadName) const {
    (void)gamepadName;
    return getGenericMapping();
}

void InputManager::startRemapping(const std::string& action, unsigned int gamepadId) {
    if (action.empty() || gamepadId >= 8 || !m_gamepads[gamepadId].connected) {
        WIN_LOG_WARNING("Cannot start gamepad remapping without a connected gamepad and action");
        return;
    }
    m_isRemapping = true;
    m_remappingAction = action;
    m_remappingGamepadId = gamepadId;
    m_isKeyboardRemapping = false;
    m_keyboardRemappingAction.clear();
    WIN_LOG_INFO("Started remapping action: " + action + " for gamepad: " + std::to_string(gamepadId));
}

void InputManager::stopRemapping() {
    m_isRemapping = false;
    m_remappingAction.clear();
    m_remappingGamepadId = 0;
    WIN_LOG_INFO("Stopped remapping");
}

void InputManager::startKeyboardRemapping(const std::string& action) {
    if (action.empty()) {
        WIN_LOG_WARNING("Cannot start keyboard remapping without an action");
        return;
    }
    m_isRemapping = false;
    m_remappingAction.clear();
    m_remappingGamepadId = 0;
    m_isKeyboardRemapping = true;
    m_keyboardRemappingAction = action;
}

void InputManager::stopKeyboardRemapping() {
    m_isKeyboardRemapping = false;
    m_keyboardRemappingAction.clear();
}

bool InputManager::isGamepadSupported(unsigned int id) const {
    return id < 8;
}

std::vector<std::string> InputManager::getSupportedGamepadNames() const {
    std::vector<std::string> names;
    for (unsigned int i = 0; i < 8; i++) {
        if (isGamepadConnected(i)) {
            names.push_back(getGamepadName(i));
        }
    }
    return names;
}

GamepadMapping InputManager::getXboxMapping() const {
    GamepadMapping mapping;
    mapping.name = "Xbox Controller";
    mapping.gamepadId = "xbox";
    mapping.actions["A"] = SDL_GAMEPAD_BUTTON_SOUTH;
    mapping.actions["B"] = SDL_GAMEPAD_BUTTON_EAST;
    mapping.actions["X"] = SDL_GAMEPAD_BUTTON_WEST;
    mapping.actions["Y"] = SDL_GAMEPAD_BUTTON_NORTH;
    mapping.actions["LB"] = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
    mapping.actions["RB"] = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    mapping.actions["Back"] = SDL_GAMEPAD_BUTTON_BACK;
    mapping.actions["Start"] = SDL_GAMEPAD_BUTTON_START;
    mapping.actions["L3"] = SDL_GAMEPAD_BUTTON_LEFT_STICK;
    mapping.actions["R3"] = SDL_GAMEPAD_BUTTON_RIGHT_STICK;
    mapping.actions["Guide"] = SDL_GAMEPAD_BUTTON_GUIDE;
    mapping.actions["Share"] = SDL_GAMEPAD_BUTTON_MISC1;
    return mapping;
}

GamepadMapping InputManager::getPlayStationMapping() const {
    GamepadMapping mapping;
    mapping.name = "PlayStation Controller";
    mapping.gamepadId = "playstation";
    mapping.actions["Cross"] = SDL_GAMEPAD_BUTTON_SOUTH;
    mapping.actions["Circle"] = SDL_GAMEPAD_BUTTON_EAST;
    mapping.actions["Square"] = SDL_GAMEPAD_BUTTON_WEST;
    mapping.actions["Triangle"] = SDL_GAMEPAD_BUTTON_NORTH;
    mapping.actions["Share"] = SDL_GAMEPAD_BUTTON_BACK;
    mapping.actions["Options"] = SDL_GAMEPAD_BUTTON_START;
    mapping.actions["L3"] = SDL_GAMEPAD_BUTTON_LEFT_STICK;
    mapping.actions["R3"] = SDL_GAMEPAD_BUTTON_RIGHT_STICK;
    mapping.actions["PS"] = SDL_GAMEPAD_BUTTON_GUIDE;
    mapping.actions["Touchpad"] = SDL_GAMEPAD_BUTTON_TOUCHPAD;
    return mapping;
}

GamepadMapping InputManager::getNintendoMapping() const {
    GamepadMapping mapping;
    mapping.name = "Nintendo Controller";
    mapping.gamepadId = "nintendo";
    mapping.actions["B"] = SDL_GAMEPAD_BUTTON_SOUTH;
    mapping.actions["A"] = SDL_GAMEPAD_BUTTON_EAST;
    mapping.actions["Y"] = SDL_GAMEPAD_BUTTON_WEST;
    mapping.actions["X"] = SDL_GAMEPAD_BUTTON_NORTH;
    mapping.actions["L"] = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
    mapping.actions["R"] = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
    mapping.actions["Minus"] = SDL_GAMEPAD_BUTTON_BACK;
    mapping.actions["Plus"] = SDL_GAMEPAD_BUTTON_START;
    mapping.actions["L3"] = SDL_GAMEPAD_BUTTON_LEFT_STICK;
    mapping.actions["R3"] = SDL_GAMEPAD_BUTTON_RIGHT_STICK;
    mapping.actions["Home"] = SDL_GAMEPAD_BUTTON_GUIDE;
    mapping.actions["Capture"] = SDL_GAMEPAD_BUTTON_MISC1;
    return mapping;
}

GamepadMapping InputManager::getGenericMapping() const {
    GamepadMapping mapping;
    mapping.name = "Generic Controller";
    mapping.gamepadId = "generic";
    for (unsigned int i = 0; i < 12; i++) {
        mapping.actions["Button_" + std::to_string(i)] = i;
    }
    return mapping;
}

// =========================================================
// HANDLE EVENTS (Saisie texte + Backspace + UTF-8)
// =========================================================

void InputManager::handleEvents(const sf::Event& event) {
    if (event.is<sf::Event::FocusLost>()) {
        m_windowFocused = false;
        m_anyKeyPressed = false;
        m_anyMousePressed = false;
        m_anyKeyReleased = false;
        m_anyMouseReleased = false;

        for (auto& key : m_current) {
            const bool wasPressed = key.second;
            m_previous[key.first] = wasPressed;
            key.second = false;
            if (!wasPressed) continue;

            m_anyKeyReleased = true;
            TimedInput input;
            input.isKeyboard = true;
            input.key = key.first;
            input.timestamp = m_currentTime;
            addToBuffer(input);

            InputEvent released;
            released.type = InputEvent::Type::KeyReleased;
            released.code = static_cast<int>(key.first);
            released.timestamp = m_currentTime;
            m_eventQueue.push_back(released);
            notifyCallbacks(released);
        }

        for (auto& button : m_currentMouse) {
            const bool wasPressed = button.second;
            m_previousMouse[button.first] = wasPressed;
            button.second = false;
            if (!wasPressed) continue;

            m_anyMouseReleased = true;
            TimedInput input;
            input.isMouse = true;
            input.mouseButton = button.first;
            input.timestamp = m_currentTime;
            addToBuffer(input);

            InputEvent released;
            released.type = InputEvent::Type::MouseReleased;
            released.code = static_cast<int>(button.first);
            released.timestamp = m_currentTime;
            m_eventQueue.push_back(released);
            notifyCallbacks(released);
        }
        m_mouseDelta = {0.f, 0.f};
        return;
    }

    if (event.is<sf::Event::FocusGained>()) {
        m_windowFocused = true;
        m_firstMouseUpdate = true;
        return;
    }

    if (const auto* mouseEvent = event.getIf<sf::Event::MouseMoved>()) {
        m_mouseX = mouseEvent->position.x;
        m_mouseY = mouseEvent->position.y;
    } else if (const auto* mouseEvent = event.getIf<sf::Event::MouseButtonPressed>()) {
        m_mouseX = mouseEvent->position.x;
        m_mouseY = mouseEvent->position.y;
    } else if (const auto* mouseEvent = event.getIf<sf::Event::MouseButtonReleased>()) {
        m_mouseX = mouseEvent->position.x;
        m_mouseY = mouseEvent->position.y;
    } else if (const auto* wheelEvent = event.getIf<sf::Event::MouseWheelScrolled>()) {
        m_mouseX = wheelEvent->position.x;
        m_mouseY = wheelEvent->position.y;
        if (m_replayMode != ReplayMode::Playing && m_replayMode != ReplayMode::Paused &&
            std::isfinite(wheelEvent->delta) && wheelEvent->delta != 0.f) {
            TimedInput input;
            input.isMouseWheel = true;
            input.mouseWheel = wheelEvent->wheel;
            input.wheelDelta = wheelEvent->delta;
            input.isPressed = true;
            input.timestamp = m_currentTime;
            addToBuffer(input);

            InputEvent recorded;
            recorded.type = InputEvent::Type::MouseWheelScrolled;
            recorded.code = static_cast<int>(wheelEvent->wheel);
            recorded.timestamp = m_currentTime;
            recorded.value = wheelEvent->delta;
            m_pendingWheelEvents.push_back(recorded);
        }
    }

    if (const auto* keyEvent = event.getIf<sf::Event::KeyPressed>()) {
        if (m_isKeyboardRemapping) {
            if (keyEvent->code == sf::Keyboard::Key::Escape) {
                stopKeyboardRemapping();
            } else if (keyEvent->code != sf::Keyboard::Key::Unknown) {
                m_bindings[m_keyboardRemappingAction] = keyEvent->code;
                stopKeyboardRemapping();
            }
        }
    }

    if (const auto* textEvent = event.getIf<sf::Event::TextEntered>()) {
        if (!m_textActive) return;

        uint32_t cp = textEvent->unicode;
        if (cp == 8) { // Backspace
            if (!m_textInput.empty()) {
                // Supprimer le dernier caractère UTF-8 complet
                while (!m_textInput.empty() && (static_cast<unsigned char>(m_textInput.back()) & 0xC0) == 0x80) {
                    m_textInput.pop_back();
                }
                if (!m_textInput.empty()) {
                    m_textInput.pop_back();
                }
                m_textChanged = true;
            }
        }
        else if (cp >= 32 && cp != 127 && cp <= 0x10FFFF &&
                 !(cp >= 0xD800 && cp <= 0xDFFF) &&
                 utf8CodepointCount(m_textInput) < m_maxLength) {
            if (cp < 0x80) {
                m_textInput += static_cast<char>(cp);
            } else if (cp < 0x800) {
                m_textInput += static_cast<char>(0xC0 | (cp >> 6));
                m_textInput += static_cast<char>(0x80 | (cp & 0x3F));
            } else if (cp < 0x10000) {
                m_textInput += static_cast<char>(0xE0 | (cp >> 12));
                m_textInput += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                m_textInput += static_cast<char>(0x80 | (cp & 0x3F));
            } else {
                m_textInput += static_cast<char>(0xF0 | (cp >> 18));
                m_textInput += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
                m_textInput += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                m_textInput += static_cast<char>(0x80 | (cp & 0x3F));
            }
            m_textChanged = true;
        }
        return;
    }
}

bool InputManager::injectInput(const TimedInput& input) {
    if (m_replayMode == ReplayMode::Playing || m_replayMode == ReplayMode::Paused) {
        return false;
    }

    const unsigned int sourceCount =
        static_cast<unsigned int>(input.isKeyboard) +
        static_cast<unsigned int>(input.isMouse) +
        static_cast<unsigned int>(input.isMouseWheel) +
        static_cast<unsigned int>(input.isGamepad) +
        static_cast<unsigned int>(input.isGamepadAxis) +
        static_cast<unsigned int>(input.isDirection);
    if (sourceCount != 1) return false;

    if (input.isKeyboard) {
        const int key = static_cast<int>(input.key);
        if (key < 0 || key >= sf::Keyboard::KeyCount) return false;
    } else if (input.isMouse) {
        const int button = static_cast<int>(input.mouseButton);
        if (button < 0 || button >= sf::Mouse::ButtonCount) return false;
    } else if (input.isMouseWheel) {
        const int wheel = static_cast<int>(input.mouseWheel);
        if (wheel < 0 || wheel > static_cast<int>(sf::Mouse::Wheel::Horizontal) ||
            !std::isfinite(input.wheelDelta) || input.wheelDelta == 0.f) {
            return false;
        }
    } else if (input.isGamepad || input.isGamepadAxis) {
        if (input.gamepadId < 0 || input.gamepadId >= 8) return false;
        if (input.isGamepadAxis &&
            (static_cast<unsigned int>(input.gamepadAxis) >
                 static_cast<unsigned int>(GamepadAxis::DpadY) ||
             !std::isfinite(input.axisValue))) {
            return false;
        }
    } else if (input.isDirection &&
               (input.direction == Direction8Way::Neutral ||
                static_cast<unsigned int>(input.direction) >
                    static_cast<unsigned int>(Direction8Way::UpLeft))) {
        return false;
    }

    TimedInput queued = input;
    if (queued.isDirection || queued.isMouseWheel) {
        queued.isPressed = true;
    }
    m_pendingInjectedInputs.push_back(queued);
    return true;
}

void InputManager::clearInjectedInputs() {
    m_pendingInjectedInputs.clear();
    m_frameInjectedInputs.clear();
    m_injectedKeyCurrent.clear();
    m_injectedKeyPrevious.clear();
    m_injectedMouseCurrent.clear();
    m_injectedMousePrevious.clear();
    for (auto& gamepad : m_injectedGamepads) {
        gamepad = InjectedGamepadState{};
    }
}

// =========================================================
// DEBUG
// =========================================================

void InputManager::debugGamepadAxes(unsigned int id) const {
    if (id >= 8 || !m_gamepads[id].connected) {
        WIN_LOG_INFO("Gamepad " + std::to_string(id) + " not connected");
        return;
    }

    WIN_LOG_INFO("=== Gamepad " + std::to_string(id) + " : " + m_gamepads[id].name + " ===");
    WIN_LOG_INFO("  Type: " + std::string(m_gamepads[id].isPlayStation ? "PlayStation" :
                                          m_gamepads[id].isNintendo ? "Nintendo" :
                                          m_gamepads[id].isXbox ? "Xbox" : "Generic"));
    WIN_LOG_INFO("Left X: " + std::to_string(m_gamepads[id].axisLeft_X));
    WIN_LOG_INFO("Left Y: " + std::to_string(m_gamepads[id].axisLeft_Y) +
                 (m_gamepads[id].invertLeftY ? " [INVERTED]" : ""));
    WIN_LOG_INFO("Right X: " + std::to_string(m_gamepads[id].axisRight_X));
    WIN_LOG_INFO("Right Y: " + std::to_string(m_gamepads[id].axisRight_Y) +
                 (m_gamepads[id].invertRightY ? " [INVERTED]" : ""));
    WIN_LOG_INFO("Trigger L: " + std::to_string(m_gamepads[id].axisTriggerL));
    WIN_LOG_INFO("Trigger R: " + std::to_string(m_gamepads[id].axisTriggerR));
    WIN_LOG_INFO("D-Pad X: " + std::to_string(m_gamepads[id].dpadX));
    WIN_LOG_INFO("D-Pad Y: " + std::to_string(m_gamepads[id].dpadY));
}

void InputManager::debugAllGamepadInputs(unsigned int id) const {
    if (id >= 8 || !m_gamepads[id].connected) {
        WIN_LOG_INFO("Gamepad " + std::to_string(id) + " not connected");
        return;
    }

    WIN_LOG_INFO("=== Gamepad " + std::to_string(id) + " : " + m_gamepads[id].name + " ===");

    WIN_LOG_INFO("--- Boutons pressés ---");
    bool anyButton = false;
    for (const auto& btn : m_gamepads[id].buttonCurrent) {
        if (btn.second) {
            WIN_LOG_INFO("Bouton " + std::to_string(btn.first) + " : PRESSÉ (" + getGamepadButtonName(id, btn.first) + ")");
            anyButton = true;
        }
    }
    if (!anyButton) WIN_LOG_INFO("Aucun");

    WIN_LOG_INFO("--- Axes actifs ---");
    bool anyAxis = false;
    auto logAxis = [&](const char* name, float val) {
        if (std::abs(val) > 5.f) {
            WIN_LOG_INFO(std::string("  ") + name + " : " + std::to_string(val));
            anyAxis = true;
        }
    };
    logAxis("Left X", m_gamepads[id].axisLeft_X);
    logAxis("Left Y", m_gamepads[id].axisLeft_Y);
    logAxis("Right X", m_gamepads[id].axisRight_X);
    logAxis("Right Y", m_gamepads[id].axisRight_Y);
    logAxis("Trigger L", m_gamepads[id].axisTriggerL);
    logAxis("Trigger R", m_gamepads[id].axisTriggerR);
    logAxis("D-Pad X", m_gamepads[id].dpadX);
    logAxis("D-Pad Y", m_gamepads[id].dpadY);
    if (!anyAxis) WIN_LOG_INFO("Aucun");
}

// =========================================================
// UPDATE
// =========================================================

void InputManager::update(float dt) {
    if (!std::isfinite(dt) || dt < 0.f) {
        WIN_LOG_WARNING("Ignoring invalid InputManager delta time");
        dt = 0.f;
    }
    m_currentTime += dt;
    m_frameInjectedInputs.clear();

    m_eventQueue.clear();
    m_anyKeyPressed = false;
    m_anyKeyReleased = false;
    m_anyMousePressed = false;
    m_anyMouseReleased = false;
    m_anyGamepadPressed = false;
    m_anyGamepadReleased = false;

    if (m_replayMode == ReplayMode::Playing) {
        updateReplay(dt);
    } else if (m_replayMode == ReplayMode::Paused) {
        m_previous = m_current;
        m_previousMouse = m_currentMouse;
        for (unsigned int id = 0; id < 8; ++id) {
            m_previousReplayGamepads[id] = m_replayGamepads[id];
            m_replayGamepads[id].buttonPrevious = m_replayGamepads[id].buttonCurrent;
            m_replayGamepads[id].dpadXPrev = m_replayGamepads[id].dpadX;
            m_replayGamepads[id].dpadYPrev = m_replayGamepads[id].dpadY;
        }
    } else {
        updateInjectedInputs();
        updateKeyboardAndMouse();
        updateGamepads();
        updateMouseDelta();
        m_eventQueue.insert(m_eventQueue.end(), m_pendingWheelEvents.begin(),
                            m_pendingWheelEvents.end());
    }

    // Enregistrement des changements de direction dans le buffer pour les combos directionnels
    Direction8Way dir = getCurrentDirection();
    if (dir != m_lastDirection) {
        m_lastDirection = dir;
        if (dir != Direction8Way::Neutral) {
            TimedInput ti;
            ti.isDirection = true;
            ti.direction = dir;
            ti.isPressed = true;
            ti.timestamp = m_currentTime;
            addToBuffer(ti);
        }
    }

    updateShortcuts();
    clearOldBuffer();
    updateCombos(dt);

    if (m_replayMode == ReplayMode::Recording) {
        recordCurrentFrame(dt);
    }
    m_pendingWheelEvents.clear();
}

void InputManager::setTargetFrameRate(float fps) {
    if (!std::isfinite(fps) || fps <= 0.f) {
        WIN_LOG_WARNING("Ignoring invalid replay target frame rate");
        return;
    }
    m_targetFrameTime = 1.f / fps;
}

float InputManager::getTargetFrameRate() const {
    return m_targetFrameTime > 0.f ? 1.f / m_targetFrameTime : 0.f;
}

void InputManager::update() {
    update(1.f / 60.f);
}

void InputManager::clearPendingEvents() {
    m_eventQueue.clear();
}

} // namespace win