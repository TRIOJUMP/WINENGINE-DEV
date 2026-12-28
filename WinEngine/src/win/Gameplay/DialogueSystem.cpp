// win/Gameplay/DialogueSystem.cpp
#include <win/Gameplay/DialogueSystem.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Resources/ResourceManager.hpp>
#include <win/Animation/AnimationSystem.hpp>
#include <win/Effects/TextEffect.hpp>
#include <win/Entity/EntityManager.hpp>
#include <win/UI/HUD.hpp>
#include <win/Utils/Logger.hpp>
#include <win/Gameplay/InventorySystem.hpp>
#include <win/Gameplay/QuestSystem.hpp>
#include <fstream>
#include <sstream>
#include <cmath>
#include <random>
#include <cstring>

namespace win {
namespace Dialogue {

// =========================================================
// FONCTIONS STATIQUES
// =========================================================

static sf::Texture& getDummyTexture() {
    static sf::Texture texture;
    static bool initialized = false;
    if (!initialized) {
        (void)texture.resize({1, 1});
        initialized = true;
    }
    return texture;
}

static sf::Font& getDummyFont() {
    static sf::Font font;
    static bool initialized = false;
    if (!initialized) {
        initialized = true;
        const char* candidates[] = {
            "C:/Windows/Fonts/segoeui.ttf",
            "C:/Windows/Fonts/arial.ttf",
            "C:/Windows/Fonts/consola.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
        };
        for (const char* path : candidates) {
            if (font.openFromFile(path)) break;
        }
    }
    return font;
}

static bool compareNumbers(double a, double b, CompareOp op) {
    switch (op) {
        case CompareOp::GreaterEqual: return a >= b;
        case CompareOp::Greater: return a > b;
        case CompareOp::Equal: return a == b;
        case CompareOp::NotEqual: return a != b;
        case CompareOp::Less: return a < b;
        case CompareOp::LessEqual: return a <= b;
    }
    return false;
}

static nlohmann::json conditionToJson(const Condition& c) {
    nlohmann::json j;
    j["type"] = (int)c.type; j["target"] = c.target; j["intValue"] = c.intValue; j["floatValue"] = c.floatValue;
    j["op"] = (int)c.op; j["strValue"] = c.strValue;
    for (const auto& ch : c.children) j["children"].push_back(conditionToJson(ch));
    return j;
}

static Condition conditionFromJson(const nlohmann::json& j) {
    Condition c;
    c.type = (ConditionType)j.value("type", 0); c.target = j.value("target", ""); c.intValue = j.value("intValue", 0);
    c.floatValue = j.value("floatValue", 0.f); c.op = (CompareOp)j.value("op", 0); c.strValue = j.value("strValue", "");
    if (j.contains("children") && j["children"].is_array())
        for (const auto& ch : j["children"]) c.children.push_back(conditionFromJson(ch));
    return c;
}

static nlohmann::json actionToJson(const Action& a) {
    return {{"type", (int)a.type}, {"target", a.target}, {"intValue", a.intValue}, {"floatValue", a.floatValue},
            {"delay", a.delay}, {"x", a.position.x}, {"y", a.position.y}, {"strValue", a.strValue}};
}

static Action actionFromJson(const nlohmann::json& j) {
    Action a;
    a.type = (ActionType)j.value("type", 0); a.target = j.value("target", ""); a.intValue = j.value("intValue", 1);
    a.floatValue = j.value("floatValue", 0.f); a.delay = j.value("delay", 0.f);
    a.position = {j.value("x", 0.f), j.value("y", 0.f)}; a.strValue = j.value("strValue", "");
    return a;
}

// =========================================================
// CONDITION EVALUATION
// =========================================================

bool Condition::evaluate() const {
    switch (type) {
        case ConditionType::None:
            return true;

        case ConditionType::Random: {
            static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
            std::uniform_int_distribution<int> dist(0, 99);
            return dist(rng) < intValue;
        }

        case ConditionType::And: {
            for (const auto& child : children) {
                if (!child.evaluate()) return false;
            }
            return true;
        }

        case ConditionType::Or: {
            for (const auto& child : children) {
                if (child.evaluate()) return true;
            }
            return false;
        }

        case ConditionType::Not:
            return !children.empty() && !children[0].evaluate();

        case ConditionType::Custom:
            if (customCheck) return customCheck();
            return false;

        default:
            return false;
    }
}

// =========================================================
// ACTION EXECUTION
// =========================================================

void Action::execute() const {
    if (type == ActionType::None) return;
    if (customAction) customAction();
}

// =========================================================
// DIALOGUE NODE SERIALIZATION
// =========================================================

nlohmann::json DialogueNode::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["type"] = static_cast<int>(type);
    j["speaker"] = speaker;
    j["text"] = text;
    j["emotion"] = static_cast<int>(emotion);
    j["textDelay"] = textDelay;
    j["autoAdvance"] = autoAdvance;
    j["typeSound"] = typeSound;
    j["backgroundMusic"] = backgroundMusic;
    j["backgroundImage"] = backgroundImage;
    j["portraitId"] = portraitId;
    j["portraitAnimationId"] = portraitAnimationId;
    j["textEffectType"] = textEffectType;
    j["textEffectSpeed"] = textEffectSpeed;

    for (const auto& choice : choices) {
        nlohmann::json cj;
        cj["text"] = choice.text;
        cj["nextNodeId"] = choice.nextNodeId;
        if (choice.condition.type != ConditionType::None) cj["condition"] = conditionToJson(choice.condition);
        if (choice.onSelect.type != ActionType::None) cj["onSelect"] = actionToJson(choice.onSelect);
        if (!choice.enabled) cj["enabled"] = false;
        if (!choice.visible) cj["visible"] = false;
        j["choices"].push_back(cj);
    }

    if (condition.type != ConditionType::None) j["condition"] = conditionToJson(condition);
    if (onEnter.type != ActionType::None) j["onEnter"] = actionToJson(onEnter);
    if (onExit.type != ActionType::None) j["onExit"] = actionToJson(onExit);

    for (const auto& next : nextNodes) {
        j["nextNodes"].push_back(next);
    }

    return j;
}

DialogueNode DialogueNode::fromJson(const nlohmann::json& j) {
    DialogueNode node;
    node.id = j.value("id", "");
    node.type = static_cast<NodeType>(j.value("type", 0));
    node.speaker = j.value("speaker", "");
    node.text = j.value("text", "");
    node.emotion = static_cast<Emotion>(j.value("emotion", 0));
    node.textDelay = j.value("textDelay", 0.05f);
    node.autoAdvance = j.value("autoAdvance", 0.f);
    node.typeSound = j.value("typeSound", "");
    node.backgroundMusic = j.value("backgroundMusic", "");
    node.backgroundImage = j.value("backgroundImage", "");
    node.portraitId = j.value("portraitId", "");
    node.portraitAnimationId = j.value("portraitAnimationId", "");
    node.textEffectType = j.value("textEffectType", 1);
    node.textEffectSpeed = j.value("textEffectSpeed", 1.f);

    if (j.contains("choices")) {
        for (const auto& cj : j["choices"]) {
            DialogueChoice choice;
            choice.text = cj.value("text", "");
            choice.nextNodeId = cj.value("nextNodeId", "");
            if (cj.contains("condition")) choice.condition = conditionFromJson(cj["condition"]);
            if (cj.contains("onSelect")) choice.onSelect = actionFromJson(cj["onSelect"]);
            choice.enabled = cj.value("enabled", true);
            choice.visible = cj.value("visible", true);
            node.choices.push_back(choice);
        }
    }

    if (j.contains("condition")) node.condition = conditionFromJson(j["condition"]);
    if (j.contains("onEnter")) node.onEnter = actionFromJson(j["onEnter"]);
    if (j.contains("onExit")) node.onExit = actionFromJson(j["onExit"]);

    if (j.contains("nextNodes")) {
        for (const auto& n : j["nextNodes"]) {
            node.nextNodes.push_back(n.get<std::string>());
        }
    }

    return node;
}

void DialogueNode::toIni(CSimpleIniA& ini, const std::string& section) const {
    ini.SetValue(section.c_str(), "id", id.c_str());
    ini.SetValue(section.c_str(), "speaker", speaker.c_str());
    ini.SetValue(section.c_str(), "text", text.c_str());
    ini.SetLongValue(section.c_str(), "emotion", static_cast<int>(emotion));
    ini.SetDoubleValue(section.c_str(), "textDelay", textDelay);
    ini.SetDoubleValue(section.c_str(), "autoAdvance", autoAdvance);
    ini.SetValue(section.c_str(), "typeSound", typeSound.c_str());
    ini.SetValue(section.c_str(), "backgroundMusic", backgroundMusic.c_str());
    ini.SetValue(section.c_str(), "backgroundImage", backgroundImage.c_str());
    ini.SetValue(section.c_str(), "portraitId", portraitId.c_str());
    ini.SetValue(section.c_str(), "portraitAnimationId", portraitAnimationId.c_str());
    ini.SetLongValue(section.c_str(), "textEffectType", textEffectType);
    ini.SetDoubleValue(section.c_str(), "textEffectSpeed", textEffectSpeed);

    std::string nextStr;
    for (const auto& n : nextNodes) {
        if (!nextStr.empty()) nextStr += ",";
        nextStr += n;
    }
    ini.SetValue(section.c_str(), "next", nextStr.c_str());

    for (size_t i = 0; i < choices.size(); i++) {
        std::string choiceSection = section + "_choice" + std::to_string(i);
        ini.SetValue(choiceSection.c_str(), "text", choices[i].text.c_str());
        ini.SetValue(choiceSection.c_str(), "next", choices[i].nextNodeId.c_str());
    }
}

DialogueNode DialogueNode::fromIni(CSimpleIniA& ini, const std::string& section) {
    DialogueNode node;
    node.id = ini.GetValue(section.c_str(), "id", "");
    node.speaker = ini.GetValue(section.c_str(), "speaker", "");
    node.text = ini.GetValue(section.c_str(), "text", "");
    node.emotion = static_cast<Emotion>(ini.GetLongValue(section.c_str(), "emotion", 0));
    node.textDelay = static_cast<float>(ini.GetDoubleValue(section.c_str(), "textDelay", 0.05));
    node.autoAdvance = static_cast<float>(ini.GetDoubleValue(section.c_str(), "autoAdvance", 0.0));
    node.typeSound = ini.GetValue(section.c_str(), "typeSound", "");
    node.backgroundMusic = ini.GetValue(section.c_str(), "backgroundMusic", "");
    node.backgroundImage = ini.GetValue(section.c_str(), "backgroundImage", "");
    node.portraitId = ini.GetValue(section.c_str(), "portraitId", "");
    node.portraitAnimationId = ini.GetValue(section.c_str(), "portraitAnimationId", "");
    node.textEffectType = static_cast<int>(ini.GetLongValue(section.c_str(), "textEffectType", 1));
    node.textEffectSpeed = static_cast<float>(ini.GetDoubleValue(section.c_str(), "textEffectSpeed", 1.0));

    const char* nextStr = ini.GetValue(section.c_str(), "next", "");
    if (nextStr) {
        std::string s = nextStr;
        size_t pos = 0;
        while ((pos = s.find(',')) != std::string::npos) {
            node.nextNodes.push_back(s.substr(0, pos));
            s.erase(0, pos + 1);
        }
        if (!s.empty()) node.nextNodes.push_back(s);
    }

    int choiceIdx = 0;
    while (true) {
        std::string choiceSection = section + "_choice" + std::to_string(choiceIdx);
        const char* choiceText = ini.GetValue(choiceSection.c_str(), "text", nullptr);
        if (!choiceText) break;

        DialogueChoice choice;
        choice.text = choiceText;
        choice.nextNodeId = ini.GetValue(choiceSection.c_str(), "next", "");
        node.choices.push_back(choice);
        choiceIdx++;
    }

    return node;
}

// =========================================================
// DIALOGUE VARIABLES IMPLEMENTATION
// =========================================================

bool DialogueVariables::getBool(const std::string& key, bool defaultValue) const {
    auto it = m_bools.find(key);
    return it != m_bools.end() ? it->second : defaultValue;
}

int DialogueVariables::getInt(const std::string& key, int defaultValue) const {
    auto it = m_ints.find(key);
    return it != m_ints.end() ? it->second : defaultValue;
}

float DialogueVariables::getFloat(const std::string& key, float defaultValue) const {
    auto it = m_floats.find(key);
    return it != m_floats.end() ? it->second : defaultValue;
}

std::string DialogueVariables::getString(const std::string& key, const std::string& defaultValue) const {
    auto it = m_strings.find(key);
    return it != m_strings.end() ? it->second : defaultValue;
}

void DialogueVariables::startTimer(const std::string& key) {
    m_timers[key] = std::chrono::steady_clock::now();
}

float DialogueVariables::getTimerElapsed(const std::string& key) const {
    auto it = m_timers.find(key);
    if (it != m_timers.end()) {
        auto elapsed = std::chrono::steady_clock::now() - it->second;
        return std::chrono::duration<float>(elapsed).count();
    }
    return 0.f;
}

bool DialogueVariables::isTimerExpired(const std::string& key, float duration) const {
    return getTimerElapsed(key) >= duration;
}

void DialogueVariables::clear() {
    m_bools.clear();
    m_ints.clear();
    m_floats.clear();
    m_strings.clear();
    m_timers.clear();
}

nlohmann::json DialogueVariables::toJson() const {
    nlohmann::json j;
    j["bools"] = m_bools;
    j["ints"] = m_ints;
    j["floats"] = m_floats;
    j["strings"] = m_strings;
    return j;
}

void DialogueVariables::fromJson(const nlohmann::json& j) {
    if (j.contains("bools")) {
        for (auto& [key, val] : j["bools"].items()) m_bools[key] = val.get<bool>();
    }
    if (j.contains("ints")) {
        for (auto& [key, val] : j["ints"].items()) m_ints[key] = val.get<int>();
    }
    if (j.contains("floats")) {
        for (auto& [key, val] : j["floats"].items()) m_floats[key] = val.get<float>();
    }
    if (j.contains("strings")) {
        for (auto& [key, val] : j["strings"].items()) m_strings[key] = val.get<std::string>();
    }
}

void DialogueVariables::toIni(CSimpleIniA& ini, const std::string& section) const {
    for (const auto& [key, val] : m_bools) {
        ini.SetBoolValue(section.c_str(), key.c_str(), val);
    }
    for (const auto& [key, val] : m_ints) {
        ini.SetLongValue(section.c_str(), key.c_str(), val);
    }
    for (const auto& [key, val] : m_floats) {
        ini.SetDoubleValue(section.c_str(), key.c_str(), val);
    }
    for (const auto& [key, val] : m_strings) {
        ini.SetValue(section.c_str(), key.c_str(), val.c_str());
    }
}

void DialogueVariables::fromIni(CSimpleIniA& ini, const std::string& section) {
    CSimpleIniA::TNamesDepend keys;
    ini.GetAllKeys(section.c_str(), keys);
    for (const auto& key : keys) {
        std::string keyName = key.pItem;

        bool boolVal = false;
if (ini.GetBoolValue(section.c_str(), keyName.c_str(), boolVal)) {
            m_bools[keyName] = boolVal;
            continue;
        }

        long longVal = ini.GetLongValue(section.c_str(), keyName.c_str(), 0);
        if (longVal != 0 || ini.GetValue(section.c_str(), keyName.c_str(), nullptr) != nullptr) {
            m_ints[keyName] = static_cast<int>(longVal);
            continue;
        }

        double doubleVal = ini.GetDoubleValue(section.c_str(), keyName.c_str(), 0.0);
        if (doubleVal != 0.0) {
            m_floats[keyName] = static_cast<float>(doubleVal);
            continue;
        }

        const char* strVal = ini.GetValue(section.c_str(), keyName.c_str(), nullptr);
        if (strVal) {
            m_strings[keyName] = strVal;
        }
    }
}

// =========================================================
// DIALOGUE MANAGER CONSTRUCTOR / DESTRUCTOR
// =========================================================

DialogueManager::DialogueManager()
    : m_portraitSprite(std::make_unique<sf::Sprite>(getDummyTexture())),
      m_speakerText(getDummyFont(), "", 24),
      m_dialogueText(getDummyFont(), "", 18),
      m_continueIndicator(getDummyFont(), "â–¼", 20) {

    m_backgroundShape.setFillColor(sf::Color::Transparent);
    m_portraitBg.setFillColor(sf::Color::Transparent);
    m_dialogueBox.setFillColor(m_style.backgroundColor);
    m_dialogueBox.setOutlineThickness(m_style.borderThickness);
    m_dialogueBox.setOutlineColor(m_style.borderColor);
    m_continueIndicator.setFillColor(m_style.continueIndicatorColor);

    WIN_LOG_INFO("DialogueManager created");
}

DialogueManager::~DialogueManager() = default;

// =========================================================
// TEXT EFFECT CONVERSION
// =========================================================

std::string DialogueManager::textEffectTypeToString(int type) const {
    switch (type) {
        case 0: return "none";
        case 1: return "typewriter";
        case 2: return "wave";
        case 3: return "shake";
        case 4: return "rainbow";
        case 5: return "fadein";
        case 6: return "fadeout";
        case 7: return "bounce";
        case 8: return "glitch";
        case 9: return "neon";
        case 10: return "gradient";
        default: return "none";
    }
}

int DialogueManager::stringToTextEffectType(const std::string& str) {
    std::string s = str;
    for (auto& c : s) c = std::tolower(c);

    if (s == "typewriter") return 1;
    if (s == "wave") return 2;
    if (s == "shake") return 3;
    if (s == "rainbow") return 4;
    if (s == "fadein") return 5;
    if (s == "fadeout") return 6;
    if (s == "bounce") return 7;
    if (s == "glitch") return 8;
    if (s == "neon") return 9;
    if (s == "gradient") return 10;
    return 0;
}

void DialogueManager::setTextEffectType(int type, float speed) {
    m_currentTextEffectType = type;
    m_currentTextEffectSpeed = speed;
    applyCurrentTextEffect();
}

void DialogueManager::setTextEffectSpeed(float speed) {
    m_currentTextEffectSpeed = speed;
    if (m_textEffect && !m_currentTextEffectId.empty()) {
        m_textEffect->setSpeed(m_currentTextEffectId, speed);
    }
}

void DialogueManager::applyCurrentTextEffect() {
    if (!m_textEffect) return;

    stopTextEffect();

    if (m_currentTextEffectType == 0) return;

    m_currentTextEffectId = "dialogue_effect_" + std::to_string(std::rand());

    Effects::TextEffectType teType;
    switch (m_currentTextEffectType) {
        case 1: teType = Effects::TextEffectType::Typewriter; break;
        case 2: teType = Effects::TextEffectType::Wave; break;
        case 3: teType = Effects::TextEffectType::Shake; break;
        case 4: teType = Effects::TextEffectType::Rainbow; break;
        case 5: teType = Effects::TextEffectType::FadeIn; break;
        case 6: teType = Effects::TextEffectType::FadeOut; break;
        case 7: teType = Effects::TextEffectType::Bounce; break;
        case 8: teType = Effects::TextEffectType::Glitch; break;
        case 9: teType = Effects::TextEffectType::Neon; break;
        case 10: teType = Effects::TextEffectType::Gradient; break;
        default: teType = Effects::TextEffectType::None; break;
    }

    m_textEffect->addText(m_currentTextEffectId, m_displayText,
                          *m_style.font, m_style.textFontSize,
                          m_style.textColor, m_dialogueText.getPosition(), teType);
    m_textEffect->setSpeed(m_currentTextEffectId, m_currentTextEffectSpeed);
    m_textEffect->setActive(m_currentTextEffectId, true);

    if (m_currentTextEffectType == 9) {
        m_textEffect->setNeon(m_currentTextEffectId, true, sf::Color::Cyan, 2.f);
    } else if (m_currentTextEffectType == 8) {
        m_textEffect->setGlitch(m_currentTextEffectId, true, 0.1f);
    } else if (m_currentTextEffectType == 10) {
        m_textEffect->setGradient(m_currentTextEffectId, true,
                                   sf::Color::Red, sf::Color::Blue, true);
    }

    m_textEffect->restart(m_currentTextEffectId);
}

void DialogueManager::stopTextEffect() {
    if (m_textEffect && !m_currentTextEffectId.empty()) {
        m_textEffect->removeText(m_currentTextEffectId);
        m_currentTextEffectId.clear();
    }
}

// =========================================================
// INITIALISATION
// =========================================================

void DialogueManager::init(ResourceManager& resourceManager) {
    m_resourceManager = &resourceManager;

    if (m_style.fontId.empty()) {
        m_style.font = &getDummyFont();
    } else {
        setFont(m_style.fontId);
    }

    m_speakerText.setFont(*m_style.font);
    m_dialogueText.setFont(*m_style.font);
    m_continueIndicator.setFont(*m_style.font);

    m_dialogueBox.setFillColor(m_style.backgroundColor);
    m_dialogueBox.setOutlineThickness(m_style.borderThickness);
    m_dialogueBox.setOutlineColor(m_style.borderColor);
    m_speakerText.setFillColor(m_style.speakerColor);
    m_dialogueText.setFillColor(m_style.textColor);
    m_continueIndicator.setFillColor(m_style.continueIndicatorColor);

    updateLayout();
    WIN_LOG_INFO("DialogueManager initialized");
}

void DialogueManager::setStyle(const DialogueStyle& style) {
    sf::Font* prevFont = m_style.font;
    m_style = style;
    if (!m_style.font) {
        if (!m_style.fontId.empty() && m_resourceManager && m_resourceManager->hasFont(m_style.fontId)) {
            m_style.font = &m_resourceManager->getFont(m_style.fontId);
        } else {
            m_style.font = prevFont ? prevFont : &getDummyFont();
        }
    }
    m_dialogueBox.setFillColor(style.backgroundColor);
    m_dialogueBox.setOutlineThickness(style.borderThickness);
    m_dialogueBox.setOutlineColor(style.borderColor);
    m_speakerText.setFillColor(style.speakerColor);
    m_dialogueText.setFillColor(style.textColor);
    m_continueIndicator.setFillColor(style.continueIndicatorColor);
    updateLayout();
}

void DialogueManager::setFont(sf::Font& font) {
    m_style.font = &font;
    m_speakerText.setFont(font);
    m_dialogueText.setFont(font);
    m_continueIndicator.setFont(font);
    for (auto& text : m_choiceTexts) {
        text.setFont(font);
    }
}

void DialogueManager::setFont(const std::string& fontId) {
    m_style.fontId = fontId;
    if (m_resourceManager && m_resourceManager->hasFont(fontId)) {
        setFont(m_resourceManager->getFont(fontId));
    }
}

// =========================================================
// CHARGEMENT DES TEXTURES
// =========================================================

void DialogueManager::loadTextureFromManager(sf::Texture*& texture, const std::string& textureId) {
    if (!m_resourceManager) return;
    if (m_resourceManager->hasTexture(textureId)) {
        texture = &m_resourceManager->getTexture(textureId);
    }
}

sf::Texture* DialogueManager::getTexture(const std::string& textureId) {
    if (!m_resourceManager) return &getDummyTexture();
    if (m_resourceManager->hasTexture(textureId)) {
        return &m_resourceManager->getTexture(textureId);
    }
    return &getDummyTexture();
}

void DialogueManager::registerSound(const std::string& id, const std::string& soundPath) {
    m_soundMap[id] = soundPath;
    if (m_audioManager && !m_audioManager->isLoaded(id)) {
        m_audioManager->loadSound(id, soundPath);
    }
}

// =========================================================
// CHARGEMENT DES DIALOGUES (INI)
// =========================================================

bool DialogueManager::loadFromINI(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadFile(filePath.c_str()) < 0) {
        WIN_LOG_ERROR("Cannot open INI file: " + filePath);
        return false;
    }

    clear();

    // Lire la configuration
    m_style.defaultTextEffectType = static_cast<int>(ini.GetLongValue("Dialogue", "defaultTextEffectType", 1));
    m_style.defaultTextEffectSpeed = static_cast<float>(ini.GetDoubleValue("Dialogue", "textEffectSpeed", 1.0));
    m_style.enableTextEffect = ini.GetBoolValue("Dialogue", "enableTextEffect", true);
    m_style.typingSpeed = static_cast<float>(ini.GetDoubleValue("Dialogue", "typingSpeed", 0.05));
    m_rootNodeId = ini.GetValue("Dialogue", "root", "");

    // Lire les dialogues
    int nodeCount = static_cast<int>(ini.GetLongValue("Nodes", "count", 0));
    for (int i = 0; i < nodeCount; i++) {
        std::string section = "Node" + std::to_string(i);
        DialogueNode node = DialogueNode::fromIni(ini, section);
        if (!node.id.empty()) {
            m_nodes[node.id] = node;
        }
    }

    WIN_LOG_INFO("Dialogue loaded from INI: " + filePath);
    return true;
}

bool DialogueManager::saveToINI(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();

    ini.SetValue("Dialogue", "root", m_rootNodeId.c_str());
    ini.SetLongValue("Dialogue", "defaultTextEffectType", m_style.defaultTextEffectType);
    ini.SetDoubleValue("Dialogue", "textEffectSpeed", m_style.defaultTextEffectSpeed);
    ini.SetBoolValue("Dialogue", "enableTextEffect", m_style.enableTextEffect);
    ini.SetDoubleValue("Dialogue", "typingSpeed", m_style.typingSpeed);

    int nodeCount = 0;
    for (const auto& [id, node] : m_nodes) {
        std::string section = "Node" + std::to_string(nodeCount);
        node.toIni(ini, section);
        nodeCount++;
    }
    ini.SetLongValue("Nodes", "count", nodeCount);

    return ini.SaveFile(filePath.c_str()) >= 0;
}

bool DialogueManager::loadFromINIString(const std::string& iniString) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadData(iniString.c_str()) < 0) return false;

    clear();

    m_style.defaultTextEffectType = static_cast<int>(ini.GetLongValue("Dialogue", "defaultTextEffectType", 1));
    m_style.defaultTextEffectSpeed = static_cast<float>(ini.GetDoubleValue("Dialogue", "textEffectSpeed", 1.0));
    m_style.enableTextEffect = ini.GetBoolValue("Dialogue", "enableTextEffect", true);
    m_style.typingSpeed = static_cast<float>(ini.GetDoubleValue("Dialogue", "typingSpeed", 0.05));
    m_rootNodeId = ini.GetValue("Dialogue", "root", "");

    int nodeCount = static_cast<int>(ini.GetLongValue("Nodes", "count", 0));
    for (int i = 0; i < nodeCount; i++) {
        std::string section = "Node" + std::to_string(i);
        DialogueNode node = DialogueNode::fromIni(ini, section);
        if (!node.id.empty()) {
            m_nodes[node.id] = node;
        }
    }

    return true;
}

std::string DialogueManager::exportToINIString() const {
    CSimpleIniA ini;
    ini.SetUnicode();

    ini.SetValue("Dialogue", "root", m_rootNodeId.c_str());
    ini.SetLongValue("Dialogue", "defaultTextEffectType", m_style.defaultTextEffectType);
    ini.SetDoubleValue("Dialogue", "textEffectSpeed", m_style.defaultTextEffectSpeed);
    ini.SetBoolValue("Dialogue", "enableTextEffect", m_style.enableTextEffect);
    ini.SetDoubleValue("Dialogue", "typingSpeed", m_style.typingSpeed);

    int nodeCount = 0;
    for (const auto& [id, node] : m_nodes) {
        std::string section = "Node" + std::to_string(nodeCount);
        node.toIni(ini, section);
        nodeCount++;
    }
    ini.SetLongValue("Nodes", "count", nodeCount);

    std::string result;
    ini.Save(result);
    return result;
}

// =========================================================
// CHARGEMENT DES DIALOGUES (JSON)
// =========================================================

bool DialogueManager::loadFromJSON(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) {
            WIN_LOG_ERROR("Cannot open dialogue file: " + filePath);
            return false;
        }

        nlohmann::json j;
        file >> j;
        clear();

        if (j.contains("nodes")) {
            for (auto& [id, nodeJson] : j["nodes"].items()) {
                DialogueNode node = DialogueNode::fromJson(nodeJson);
                node.id = id;
                m_nodes[id] = node;
            }
        }

        if (j.contains("root")) {
            m_rootNodeId = j["root"].get<std::string>();
        }

        if (j.contains("style")) {
            if (j["style"].contains("defaultTextEffectType")) {
                m_style.defaultTextEffectType = j["style"]["defaultTextEffectType"].get<int>();
            }
            if (j["style"].contains("enableTextEffect")) {
                m_style.enableTextEffect = j["style"]["enableTextEffect"].get<bool>();
            }
        }

        WIN_LOG_INFO("Dialogue loaded from JSON: " + filePath);
        return true;

    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load dialogue: " + std::string(e.what()));
        return false;
    }
}

bool DialogueManager::saveToJSON(const std::string& filePath) {
    try {
        nlohmann::json j;

        for (const auto& [id, node] : m_nodes) {
            j["nodes"][id] = node.toJson();
        }

        j["root"] = m_rootNodeId;
        j["style"]["defaultTextEffectType"] = m_style.defaultTextEffectType;
        j["style"]["enableTextEffect"] = m_style.enableTextEffect;

        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << j.dump(4);

        return true;

    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save dialogue: " + std::string(e.what()));
        return false;
    }
}

bool DialogueManager::loadFromJSONString(const std::string& jsonString) {
    try {
        nlohmann::json j = nlohmann::json::parse(jsonString);
        clear();

        if (j.contains("nodes")) {
            for (auto& [id, nodeJson] : j["nodes"].items()) {
                DialogueNode node = DialogueNode::fromJson(nodeJson);
                node.id = id;
                m_nodes[id] = node;
            }
        }

        if (j.contains("root")) {
            m_rootNodeId = j["root"].get<std::string>();
        }

        return true;

    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to parse dialogue JSON: " + std::string(e.what()));
        return false;
    }
}

std::string DialogueManager::exportToJSONString() const {
    nlohmann::json j;
    for (const auto& [id, node] : m_nodes) {
        j["nodes"][id] = node.toJson();
    }
    j["root"] = m_rootNodeId;
    return j.dump(4);
}

// =========================================================
// PORTRAITS
// =========================================================

void DialogueManager::addPortrait(const PortraitData& portrait) {
    m_portraits[portrait.id] = portrait;

    if (!portrait.textureId.empty()) {
        loadTextureFromManager(m_portraits[portrait.id].texture, portrait.textureId);
    }

    for (auto& [emotion, texId] : portrait.emotionTextureIds) {
        loadTextureFromManager(m_portraits[portrait.id].emotionTextures[emotion], texId);
    }

    for (size_t i = 0; i < portrait.frameTextureIds.size(); i++) {
        sf::Texture* tex = nullptr;
        loadTextureFromManager(tex, portrait.frameTextureIds[i]);
        if (tex) {
            m_portraits[portrait.id].frames.push_back(tex);
        }
    }
}

void DialogueManager::removePortrait(const std::string& id) {
    if (m_currentPortrait && m_currentPortrait->id == id) {
        m_currentPortrait = nullptr;
    }
    m_portraits.erase(id);
}

PortraitData* DialogueManager::getPortrait(const std::string& id) {
    auto it = m_portraits.find(id);
    return it != m_portraits.end() ? &it->second : nullptr;
}

void DialogueManager::setPortrait(const std::string& portraitId) {
    auto it = m_portraits.find(portraitId);
    if (it != m_portraits.end()) {
        m_currentPortrait = &it->second;
        m_currentEmotion = m_currentPortrait->defaultEmotion;

        stopPortraitAnim();
        updatePortraitTexture();

        if (!m_currentPortrait->defaultAnimationId.empty()) {
            playPortraitAnim(m_currentPortrait->defaultAnimationId);
        }

        if (m_onPortraitUpdate) m_onPortraitUpdate(*m_currentPortrait);
        if (m_onSetPortrait) m_onSetPortrait(portraitId);
    }
}

void DialogueManager::setPortraitTexture(const std::string& textureId, Emotion emotion) {
    if (!m_currentPortrait) return;
    if (emotion == Emotion::Neutral) {
        m_currentPortrait->textureId = textureId;
        loadTextureFromManager(m_currentPortrait->texture, textureId);
    } else {
        m_currentPortrait->emotionTextureIds[emotion] = textureId;
        loadTextureFromManager(m_currentPortrait->emotionTextures[emotion], textureId);
    }
    updatePortraitTexture();
}

void DialogueManager::setPortraitAnimationFrames(const std::vector<std::string>& frameTextureIds, float speed, bool loop) {
    if (!m_currentPortrait) return;
    m_currentPortrait->type = PortraitType::Animated;
    m_currentPortrait->frameTextureIds = frameTextureIds;
    m_currentPortrait->animationSpeed = speed;
    m_currentPortrait->loop = loop;
    m_currentPortrait->frames.clear();

    for (const auto& texId : frameTextureIds) {
        sf::Texture* tex = nullptr;
        loadTextureFromManager(tex, texId);
        if (tex) m_currentPortrait->frames.push_back(tex);
    }
}

void DialogueManager::setPortraitVisible(bool visible) {
    if (m_currentPortrait) {
        m_currentPortrait->visible = visible;
    }
}

void DialogueManager::setPortraitPosition(const sf::Vector2f& position) {
    if (m_currentPortrait) {
        m_currentPortrait->position = position;
        updatePortraitTexture();
    }
}

void DialogueManager::setPortraitSize(const sf::Vector2f& size) {
    if (m_currentPortrait) {
        m_currentPortrait->size = size;
        updatePortraitTexture();
    }
}

void DialogueManager::setPortraitColor(const sf::Color& color) {
    if (m_currentPortrait) {
        m_currentPortrait->color = color;
        m_portraitSprite->setColor(color);
    }
}

void DialogueManager::setPortraitFlip(bool flipX, bool flipY) {
    if (m_currentPortrait) {
        m_currentPortrait->flipX = flipX;
        m_currentPortrait->flipY = flipY;
        updatePortraitTexture();
    }
}

void DialogueManager::setEmotion(Emotion emotion) {
    if (m_currentPortrait) {
        m_currentEmotion = emotion;
        updatePortraitTexture();
        if (m_onEmotionChange) m_onEmotionChange(emotion);
        if (m_onSetEmotion) m_onSetEmotion(emotion);
    }
}

void DialogueManager::showPortrait() {
    if (m_currentPortrait) {
        m_currentPortrait->visible = true;
    }
}

void DialogueManager::hidePortrait() {
    if (m_currentPortrait) {
        m_currentPortrait->visible = false;
    }
}

void DialogueManager::updatePortraitTexture() {
    if (!m_currentPortrait) return;

    sf::Texture* tex = nullptr;

    auto it = m_currentPortrait->emotionTextures.find(m_currentEmotion);
    if (it != m_currentPortrait->emotionTextures.end() && it->second) {
        tex = it->second;
    } else {
        tex = m_currentPortrait->texture;
    }

    if (tex) {
        m_portraitSprite->setTexture(*tex);

        if (m_currentPortrait->textureRect.size.x > 0 && m_currentPortrait->textureRect.size.y > 0) {
            m_portraitSprite->setTextureRect(m_currentPortrait->textureRect);
            float scaleX = m_currentPortrait->size.x / static_cast<float>(m_currentPortrait->textureRect.size.x);
            float scaleY = m_currentPortrait->size.y / static_cast<float>(m_currentPortrait->textureRect.size.y);
            m_portraitSprite->setScale({scaleX, scaleY});
        } else {
            auto texSize = tex->getSize();
            if (texSize.x > 0 && texSize.y > 0) {
                float scaleX = m_currentPortrait->size.x / static_cast<float>(texSize.x);
                float scaleY = m_currentPortrait->size.y / static_cast<float>(texSize.y);
                m_portraitSprite->setScale({scaleX, scaleY});
            }
        }

        m_portraitSprite->setPosition(m_currentPortrait->position);
        m_portraitSprite->setColor(m_currentPortrait->color);

        sf::Vector2f scale = m_portraitSprite->getScale();
        if (m_currentPortrait->flipX) scale.x = -std::abs(scale.x);
        if (m_currentPortrait->flipY) scale.y = -std::abs(scale.y);
        m_portraitSprite->setScale(scale);
    }
}

// =========================================================
// PORTRAIT ANIMATIONS AVEC ANIMATIONSYSTEM
// =========================================================

void DialogueManager::initPortraitAnimationSystem() {
    if (!m_portraitAnimSystem) {
        m_portraitAnimSystem = std::make_unique<AnimationSystem>();
    }
}

void DialogueManager::addPortraitAnimation(const std::string& portraitId, const PortraitAnimationData& animation) {
    auto it = m_portraits.find(portraitId);
    if (it != m_portraits.end()) {
        it->second.animations[animation.id] = animation;
    }
}

void DialogueManager::loadPortraitSpritesheetAnim(const std::string& portraitId, const std::string& animationId,
                                                   const std::string& spriteSheetId, int frameWidth, int frameHeight,
                                                   int frameCount, float fps, int row, bool loop) {
    initPortraitAnimationSystem();

    if (m_resourceManager && m_resourceManager->hasTexture(spriteSheetId)) {
        m_portraitAnimSystem->addSpritesheet(animationId, frameWidth, frameHeight,
                                              frameCount, fps, row, loop);

        auto it = m_portraits.find(portraitId);
        if (it != m_portraits.end()) {
            it->second.type = PortraitType::AnimationSystem;
            it->second.defaultAnimationId = animationId;
        }

        WIN_LOG_INFO("Loaded spritesheet animation for portrait " + portraitId + ": " + animationId);
    } else {
        WIN_LOG_ERROR("Cannot load animation " + animationId + ": sprite sheet not found: " + spriteSheetId);
    }
}

void DialogueManager::loadPortraitFramesAnim(const std::string& portraitId, const std::string& animationId,
                                              const std::vector<std::string>& frameTextureIds, float fps, bool loop) {
    initPortraitAnimationSystem();

    std::vector<sf::Texture*> frames;
    for (const auto& texId : frameTextureIds) {
        if (m_resourceManager && m_resourceManager->hasTexture(texId)) {
            frames.push_back(&m_resourceManager->getTexture(texId));
        }
    }

    if (!frames.empty()) {
        m_portraitAnimSystem->addFrames(animationId, frames, fps, loop);

        auto it = m_portraits.find(portraitId);
        if (it != m_portraits.end()) {
            it->second.type = PortraitType::AnimationSystem;
            it->second.defaultAnimationId = animationId;
        }

        WIN_LOG_INFO("Loaded frames animation for portrait " + portraitId + ": " + animationId);
    } else {
        WIN_LOG_ERROR("Cannot load animation " + animationId + ": no valid frames");
    }
}

void DialogueManager::playPortraitAnim(const std::string& animationId, bool loop) {
    if (!m_portraitAnimSystem) {
        WIN_LOG_WARNING("Cannot play animation: AnimationSystem not initialized");
        return;
    }

    if (!m_portraitAnimSystem->has(animationId)) {
        WIN_LOG_WARNING("Animation not found: " + animationId);
        return;
    }

    m_portraitAnimSystem->play(animationId);
    m_currentPortraitAnimation = animationId;
    m_portraitAnimationPlaying = true;
    m_portraitAnimationTimer = 0.f;

    if (m_onPlayAnimation) m_onPlayAnimation(animationId);

    WIN_LOG_INFO("Playing portrait animation: " + animationId);
}

void DialogueManager::stopPortraitAnim() {
    if (m_portraitAnimSystem) {
        m_portraitAnimSystem->stop();
    }
    m_portraitAnimationPlaying = false;
    m_currentPortraitAnimation.clear();

    if (m_onStopAnimation) m_onStopAnimation();

    WIN_LOG_INFO("Stopped portrait animation");
}

void DialogueManager::setPortraitAnimSpeed(const std::string& animationId, float speed) {
    if (m_portraitAnimSystem && m_portraitAnimSystem->has(animationId)) {
        m_portraitAnimSystem->setSpeed(animationId, speed);
    }
}

void DialogueManager::pausePortraitAnim() {
    if (m_portraitAnimSystem) {
        m_portraitAnimSystem->pause();
    }
    m_portraitAnimationPlaying = false;
}

void DialogueManager::resumePortraitAnim() {
    if (m_portraitAnimSystem) {
        m_portraitAnimSystem->resume();
    }
    m_portraitAnimationPlaying = true;
}

// =========================================================
// IMAGES
// =========================================================

void DialogueManager::addImage(const std::string& id, const ImageData& image) {
    ImageData img = image;
    img.textureId = id;
    m_images[id] = img;
    createSpriteFromImage(m_images[id]);
}

void DialogueManager::showImage(const std::string& id) {
    auto it = m_images.find(id);
    if (it != m_images.end()) {
        it->second.visible = true;
        m_activeImages.push_back(it->second);
        if (m_onImageShow) m_onImageShow(it->second);
        if (m_onShowImage) m_onShowImage(id, it->second.duration);
    }
}

void DialogueManager::showImage(const ImageData& image) {
    ImageData img = image;
    if (img.textureId.empty()) {
        img.textureId = "temp_" + std::to_string(std::rand());
    }
    m_images[img.textureId] = img;
    createSpriteFromImage(m_images[img.textureId]);
    showImage(img.textureId);
}

void DialogueManager::hideImage(const std::string& id) {
    auto it = m_images.find(id);
    if (it != m_images.end()) {
        it->second.visible = false;
        m_activeImages.erase(
            std::remove_if(m_activeImages.begin(), m_activeImages.end(),
                [&id](const ImageData& img) { return img.textureId == id; }),
            m_activeImages.end()
        );
        if (m_onImageHide) m_onImageHide(id);
        if (m_onHideImage) m_onHideImage(id);
    }
}

void DialogueManager::hideAllImages() {
    for (auto& [id, img] : m_images) {
        img.visible = false;
    }
    m_activeImages.clear();
    if (m_onImageHide) m_onImageHide("");
}

void DialogueManager::setImagePosition(const std::string& id, const sf::Vector2f& position) {
    auto it = m_images.find(id);
    if (it != m_images.end()) {
        it->second.position = position;
        createSpriteFromImage(it->second);
    }
}

void DialogueManager::setImageSize(const std::string& id, const sf::Vector2f& size) {
    auto it = m_images.find(id);
    if (it != m_images.end()) {
        it->second.size = size;
        createSpriteFromImage(it->second);
    }
}

void DialogueManager::setImageColor(const std::string& id, const sf::Color& color) {
    auto it = m_images.find(id);
    if (it != m_images.end()) {
        it->second.color = color;
        auto sit = m_imageSprites.find(id);
        if (sit != m_imageSprites.end() && sit->second) {
            sit->second->setColor(color);
        }
    }
}

void DialogueManager::createSpriteFromImage(ImageData& image) {
    sf::Texture* tex = nullptr;
    if (!image.textureId.empty()) {
        tex = getTexture(image.textureId);
    } else if (image.texture) {
        tex = image.texture;
    }

    if (tex) {
        auto sprite = std::make_unique<sf::Sprite>(*tex);
        if (image.textureRect.size.x > 0 && image.textureRect.size.y > 0) {
            sprite->setTextureRect(image.textureRect);
            float scaleX = image.size.x / static_cast<float>(image.textureRect.size.x);
            float scaleY = image.size.y / static_cast<float>(image.textureRect.size.y);
            sprite->setScale({scaleX, scaleY});
        } else if (image.size.x > 0 && image.size.y > 0) {
            auto texSize = tex->getSize();
            if (texSize.x > 0 && texSize.y > 0) {
                float scaleX = image.size.x / static_cast<float>(texSize.x);
                float scaleY = image.size.y / static_cast<float>(texSize.y);
                sprite->setScale({scaleX, scaleY});
            }
        }
        sprite->setPosition(image.position);
        sprite->setColor(image.color);
        m_imageSprites[image.textureId] = std::move(sprite);
    }
}

// =========================================================
// BACKGROUND
// =========================================================

void DialogueManager::setBackground(const std::string& textureId) {
    m_currentBackground.textureId = textureId;
    m_currentBackground.texture = getTexture(textureId);
    m_backgroundShape.setTexture(m_currentBackground.texture);
    m_backgroundShape.setSize({1920, 1080});
}

void DialogueManager::setBackgroundColor(const sf::Color& color) {
    m_backgroundShape.setFillColor(color);
}

void DialogueManager::clearBackground() {
    m_backgroundShape.setTexture(nullptr);
    m_backgroundShape.setFillColor(sf::Color::Black);
}

// =========================================================
// AJOUT DE NÅ’UDS
// =========================================================

void DialogueManager::addNode(const DialogueNode& node) {
    m_nodes[node.id] = node;
}

void DialogueManager::addNode(const std::string& id, const std::string& speaker, const std::string& text,
                               const std::vector<std::string>& nextNodes) {
    DialogueNode node;
    node.id = id;
    node.speaker = speaker;
    node.text = text;
    node.nextNodes = nextNodes;
    m_nodes[id] = node;
}

void DialogueManager::setRoot(const std::string& nodeId) {
    m_rootNodeId = nodeId;
}

void DialogueManager::clear() {
    m_nodes.clear();
    m_portraits.clear();
    m_images.clear();
    m_activeImages.clear();
    m_imageSprites.clear();
    m_currentPortrait = nullptr;
    m_rootNodeId.clear();
    m_currentNodeId.clear();
    m_currentNode = nullptr;
    m_activeChoices.clear();
    m_nodeDisplayed = false;
    m_variables.clear();
    m_state = State::Inactive;
    m_currentText.clear();
    m_displayText.clear();
    m_currentCharIndex = 0;
    m_charTimer = 0.f;
    m_autoAdvanceTimer = 0.f;
    m_selectedChoice = 0;
    m_history.clear();
    stopTextEffect();
}

// =========================================================
// CONTRÃ”LE DU DIALOGUE
// =========================================================

void DialogueManager::startDialogue(const std::string& startNodeId) {
    std::string nodeId = startNodeId.empty() ? m_rootNodeId : startNodeId;
    auto it = m_nodes.find(nodeId);
    if (it == m_nodes.end()) {
        WIN_LOG_ERROR("Dialogue node not found: " + nodeId);
        return;
    }
    m_currentNode = nullptr;
    m_nodeDisplayed = false;
    m_activeChoices.clear();
    if (m_onDialogueStart) m_onDialogueStart();
    enterNode(it->second, 0);
    WIN_LOG_INFO("Dialogue started: " + nodeId);
}

void DialogueManager::next() {
    if (!m_currentNode) return;
    if (m_state == State::Typing) {
        m_skipTyping = true;
        m_displayText = m_currentText;
        m_currentCharIndex = (int)m_currentText.length();
        m_dialogueText.setString(m_displayText);
        finishTyping();                       // affiche tout, ne passe PAS au suivant
    } else if (m_state == State::Waiting) {
        buildActiveChoices();
        if (!m_activeChoices.empty()) {
            m_state = State::Choosing;
            if (m_onChoices) m_onChoices(m_activeChoices);
            updateChoicePositions();
        } else {
            advanceToNext();
        }
    }
}

void DialogueManager::finishTyping() {
    if (!m_currentNode) return;
    m_state = State::Waiting;
    m_autoAdvanceTimer = m_currentNode->autoAdvance;
    if (m_currentNode->autoAdvance > 0.f) return;
    buildActiveChoices();
    if (!m_activeChoices.empty()) {
        m_state = State::Choosing;
        if (m_onChoices) m_onChoices(m_activeChoices);
        updateChoicePositions();
    }
}

void DialogueManager::buildActiveChoices() {
    m_activeChoices.clear();
    m_selectedChoice = 0;
    if (!m_currentNode) return;
    for (const auto& choice : m_currentNode->choices) {
        if (!choice.visible) continue;
        if (!evaluateCondition(choice.condition)) continue;
        DialogueChoice c = choice;
        c.text = formatText(choice.text);
        m_activeChoices.push_back(std::move(c));
    }
}

void DialogueManager::selectNextChoice() {
    if (m_state != State::Choosing || m_activeChoices.empty()) return;
    int n = (int)m_activeChoices.size();
    for (int k = 1; k <= n; ++k) {
        int idx = (m_selectedChoice + k) % n;
        if (m_activeChoices[idx].enabled) { m_selectedChoice = idx; break; }
    }
    if (!m_style.defaultChoiceSound.empty()) playSound(m_style.defaultChoiceSound);
}

void DialogueManager::selectPreviousChoice() {
    if (m_state != State::Choosing || m_activeChoices.empty()) return;
    int n = (int)m_activeChoices.size();
    for (int k = 1; k <= n; ++k) {
        int idx = ((m_selectedChoice - k) % n + n) % n;
        if (m_activeChoices[idx].enabled) { m_selectedChoice = idx; break; }
    }
    if (!m_style.defaultChoiceSound.empty()) playSound(m_style.defaultChoiceSound);
}

void DialogueManager::chooseOption(int index) {
    if (m_state != State::Choosing || !m_currentNode) return;
    if (index < 0 || index >= (int)m_activeChoices.size()) return;

    const DialogueChoice choice = m_activeChoices[index];   // copie
    if (!choice.enabled) return;

    const DialogueNode* node = m_currentNode;
    executeAction(choice.onSelect);
    if (m_currentNode != node) return;

    m_history.push_back("> " + choice.text);
    if (m_onChoiceSelected) m_onChoiceSelected(index, choice.text);
    if (!m_style.defaultChoiceSound.empty()) playSound(m_style.defaultChoiceSound);
    if (m_currentNode != node) return;

    std::string nextId = choice.nextNodeId;
    if (nextId.empty() && !node->nextNodes.empty()) nextId = node->nextNodes[0];
    executeAction(node->onExit);
    if (m_currentNode != node) return;
    m_nodeDisplayed = false;
    jumpTo(nextId, 0);
}

void DialogueManager::advanceToNext() {
    if (!m_currentNode) return;
    if (m_currentNode->nextNodes.empty()) { stopDialogue(); return; }
    const DialogueNode* node = m_currentNode;
    std::string nextId = node->nextNodes[0];
    executeAction(node->onExit);
    if (m_currentNode != node) return;
    m_nodeDisplayed = false;
    jumpTo(nextId, 0);
}

void DialogueManager::jumpTo(const std::string& nodeId, int depth) {
    if (nodeId.empty()) { stopDialogue(); return; }
    auto it = m_nodes.find(nodeId);
    if (it == m_nodes.end()) {
        WIN_LOG_ERROR("Dialogue node not found: " + nodeId);
        stopDialogue();
        return;
    }
    enterNode(it->second, depth + 1);
}

std::string DialogueManager::formatText(const std::string& text) const {
    std::string src = m_textTransform ? m_textTransform(text) : text;
    if (src.find('{') == std::string::npos) return src;
    std::string out;
    size_t i = 0;
    while (i < src.size()) {
        if (src[i] == '{') {
            size_t e = src.find('}', i + 1);
            if (e != std::string::npos) {
                std::string key = src.substr(i + 1, e - i - 1);
                bool found = true;
                if (m_variables.hasString(key)) out += m_variables.getString(key);
                else if (m_variables.hasInt(key)) out += std::to_string(m_variables.getInt(key));
                else if (m_variables.hasFloat(key)) { std::string f = std::to_string(m_variables.getFloat(key)); f.erase(f.find_last_not_of('0') + 1); if (!f.empty() && f.back() == '.') f.pop_back(); out += f; }
                else if (m_variables.hasBool(key)) out += m_variables.getBool(key) ? "true" : "false";
                else found = false;
                if (found) { i = e + 1; continue; }
            }
        }
        out += src[i++];
    }
    return out;
}

void DialogueManager::enterNode(const DialogueNode& node, int depth) {
    if (depth > 1000) {
        WIN_LOG_ERROR("Dialogue: boucle infinie detectee a " + node.id);
        stopDialogue();
        return;
    }
    m_currentNodeId = node.id;
    m_currentNode = &node;
    m_nodeDisplayed = false;

    auto firstNext = [&](size_t i) { return node.nextNodes.size() > i ? node.nextNodes[i] : std::string(); };
    switch (node.type) {
        case NodeType::End:
            executeAction(node.onEnter);
            if (m_currentNode == &node) stopDialogue();
            return;
        case NodeType::Goto:
        case NodeType::Action:
            executeAction(node.onEnter);
            if (m_currentNode == &node) jumpTo(firstNext(0), depth);
            return;
        case NodeType::Root:
            if (node.text.empty()) {
                executeAction(node.onEnter);
                if (m_currentNode == &node) jumpTo(firstNext(0), depth);
                return;
            }
            break;
        case NodeType::Condition:
            executeAction(node.onEnter);
            if (m_currentNode != &node) return;
            jumpTo(evaluateCondition(node.condition) ? firstNext(0) : firstNext(1), depth);
            return;
        case NodeType::Random: {
            executeAction(node.onEnter);
            if (m_currentNode != &node) return;
            static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
            if (node.nextNodes.empty()) { stopDialogue(); return; }
            jumpTo(node.nextNodes[rng() % node.nextNodes.size()], depth);
            return;
        }
        default: break;
    }

    if (!evaluateCondition(node.condition)) { jumpTo(firstNext(0), depth); return; }

    m_nodeDisplayed = true;
    m_currentText = formatText(node.text);
    m_displayText.clear();
    m_currentCharIndex = 0;
    m_charTimer = 0.f;
    m_autoAdvanceTimer = 0.f;
    m_state = State::Typing;
    m_skipTyping = false;
    m_selectedChoice = 0;
    m_activeChoices.clear();

    if (node.textEffectType != 0) {
        m_currentTextEffectType = node.textEffectType;
        m_currentTextEffectSpeed = node.textEffectSpeed;
    } else {
        m_currentTextEffectType = m_style.defaultTextEffectType;
        m_currentTextEffectSpeed = m_style.defaultTextEffectSpeed;
    }

    if (node.emotion != Emotion::Neutral) setEmotion(node.emotion);
    if (!node.portraitId.empty()) setPortrait(node.portraitId);
    if (!node.portraitAnimationId.empty()) playPortraitAnim(node.portraitAnimationId);
    for (const auto& image : node.images) showImage(image);
    if (!node.backgroundMusic.empty()) playMusic(node.backgroundMusic);

    executeAction(node.onEnter);
    if (m_currentNode != &node) return;

    m_dialogueText.setString("");
    m_speakerText.setString(formatText(node.speaker));
    m_history.push_back(node.speaker.empty() ? m_currentText : formatText(node.speaker) + ": " + m_currentText);
    if (m_onTextDisplay) m_onTextDisplay(node.speaker, m_currentText);

    applyCurrentTextEffect();
    WIN_LOG_INFO("Dialogue node: " + node.id);
}

void DialogueManager::stopDialogue() {
    if (m_currentNode && m_nodeDisplayed) {
        const DialogueNode* node = m_currentNode;
        m_nodeDisplayed = false;
        executeAction(node->onExit);
    }
    m_activeChoices.clear();
    m_state = State::Finished;
    m_currentNode = nullptr;
    m_currentNodeId.clear();

    hideAllImages();
    stopTextEffect();

    if (m_onDialogueEnd) m_onDialogueEnd();

    WIN_LOG_INFO("Dialogue ended");
}

void DialogueManager::skipTyping() {
    if (m_state == State::Typing) {
        m_skipTyping = true;
    }
}

void DialogueManager::pauseDialogue() {
    if (m_state != State::Inactive && m_state != State::Paused) {
        m_state = State::Paused;

    }
}

void DialogueManager::resumeDialogue() {
    if (m_state == State::Paused) {
        m_state = State::Typing;

    }
}

// =========================================================
// EXÃ‰CUTION DES ACTIONS
// =========================================================

void DialogueManager::executeAction(const Action& action) {
    if (action.type == ActionType::None) return;

    if (action.delay > 0.f && m_timerManager && action.type != ActionType::Wait && action.type != ActionType::FadeMusic) {
        Action immediate = action;
        immediate.delay = 0.f;
        m_timerManager->after(action.delay, [this, immediate]() { executeAction(immediate); });
        return;
    }

    switch (action.type) {
        case ActionType::PlaySound:
            if (!action.target.empty()) {
                playSound(action.target);
            } else if (action.customAction) {
                action.customAction();
            }
            break;

        case ActionType::PlayMusic:
            if (!action.target.empty()) {
                playMusic(action.target);
            } else if (action.customAction) {
                action.customAction();
            }
            break;

        case ActionType::StopMusic:
            stopMusic();
            if (m_onStopMusic) m_onStopMusic();
            break;

        case ActionType::Wait:
            if (m_timerManager) {
                m_timerManager->after(action.floatValue, [this]() {
                    if (m_state == State::Waiting) {
                        next();
                    }
                });
            }
            break;

        case ActionType::SetVariable:
            m_variables.setInt(action.target, action.intValue);
            if (m_onSetVariable) m_onSetVariable(action.target, action.intValue);
            break;

        case ActionType::SetFlag:
            m_variables.setBool(action.target, true);
            if (m_onSetVariable) m_onSetVariable(action.target, 1);
            break;

        case ActionType::ClearFlag:
            m_variables.setBool(action.target, false);
            if (m_onSetVariable) m_onSetVariable(action.target, 0);
            break;

        case ActionType::ShowImage:
            if (!action.target.empty()) {
                showImage(action.target);
            }
            break;

        case ActionType::HideImage:
            if (!action.target.empty()) {
                hideImage(action.target);
            } else {
                hideAllImages();
            }
            break;

        case ActionType::ShowPortrait:
            showPortrait();
            if (m_currentPortrait && m_onSetPortrait) m_onSetPortrait(m_currentPortrait->id);
            break;

        case ActionType::HidePortrait:
            hidePortrait();
            break;

        case ActionType::SetEmotion:
            setEmotion(static_cast<Emotion>(action.intValue));
            break;

        case ActionType::PlayAnimation:
            if (m_currentPortrait && m_portraitAnimSystem && !action.target.empty()) {
                playPortraitAnim(action.target);
            }
            break;

        case ActionType::StopAnimation:
            stopPortraitAnim();
            break;

        case ActionType::FadeMusic:
            if (action.floatValue > 0.f && m_audioManager && !m_currentMusic.empty()) {
                m_audioManager->fadeVolume(m_currentMusic, action.floatValue, action.delay);
            }
            break;

        case ActionType::AddVariable:
            m_variables.setInt(action.target, m_variables.getInt(action.target, 0) + action.intValue);
            if (m_onSetVariable) m_onSetVariable(action.target, m_variables.getInt(action.target, 0));
            break;
        case ActionType::SetString:
            m_variables.setString(action.target, action.strValue);
            break;
        case ActionType::GiveItem:
            if (m_inventory) m_inventory->addItem(action.target, std::max(1, action.intValue));
            if (m_questManager) m_questManager->addItemCount(action.target, std::max(1, action.intValue));
            if (action.customAction) action.customAction();
            break;
        case ActionType::RemoveItem:
            if (m_inventory) m_inventory->removeItem(action.target, std::max(1, action.intValue));
            if (m_questManager) m_questManager->removeItemCount(action.target, std::max(1, action.intValue));
            if (action.customAction) action.customAction();
            break;
        case ActionType::GiveGold:
            if (m_inventory) m_inventory->addGold(action.intValue);
            if (m_questManager) m_questManager->addPlayerGold(action.intValue);
            if (action.customAction) action.customAction();
            break;
        case ActionType::RemoveGold:
            if (m_inventory) m_inventory->removeGold(action.intValue);
            if (action.customAction) action.customAction();
            break;
        case ActionType::StartQuest:
            if (m_questManager) m_questManager->startQuest(action.target);
            if (action.customAction) action.customAction();
            break;
        case ActionType::CompleteQuest:
            if (m_questManager) m_questManager->completeQuest(action.target);   // exige les objectifs finis
            if (action.customAction) action.customAction();
            break;
        default:   // Teleport, SpawnEntity, Custom : à toi (customAction)
            if (action.customAction) action.customAction();
            break;
    }
}

bool DialogueManager::evaluateCondition(const Condition& condition) {
    if (condition.type == ConditionType::None) return true;

    switch (condition.type) {
        case ConditionType::Variable: {
            if (m_onCheckVariable && m_onCheckVariable(condition.target, condition.intValue)) return true;
            if (!condition.strValue.empty()) {
                bool eq = m_variables.getString(condition.target, "") == condition.strValue;
                return condition.op == CompareOp::NotEqual ? !eq : eq;
            }
            double value = 0.0;
            if (m_variables.hasInt(condition.target)) value = m_variables.getInt(condition.target);
            else if (m_variables.hasFloat(condition.target)) value = m_variables.getFloat(condition.target);
            else if (m_variables.hasBool(condition.target)) value = m_variables.getBool(condition.target) ? 1.0 : 0.0;
            double ref = m_variables.hasFloat(condition.target) && !m_variables.hasInt(condition.target) ? condition.floatValue : condition.intValue;
            return compareNumbers(value, ref, condition.op);
        }
        case ConditionType::Flag:   return m_variables.getBool(condition.target, false);
        case ConditionType::Timer:  return m_variables.isTimerExpired(condition.target, condition.floatValue);
        case ConditionType::Random: {
            static std::mt19937 rng(std::chrono::steady_clock::now().time_since_epoch().count());
            std::uniform_int_distribution<int> dist(0, 99);
            return dist(rng) < condition.intValue;
        }
        case ConditionType::And:
            for (const auto& c : condition.children) if (!evaluateCondition(c)) return false;
            return true;
        case ConditionType::Or:
            for (const auto& c : condition.children) if (evaluateCondition(c)) return true;
            return false;
        case ConditionType::Not:
            return !condition.children.empty() && !evaluateCondition(condition.children[0]);
        case ConditionType::Custom:
            return condition.customCheck ? condition.customCheck() : false;

        case ConditionType::HasItem:
            return m_inventory && compareNumbers(m_inventory->getItemCount(condition.target), std::max(1, condition.intValue), condition.op);
        case ConditionType::HasQuest:
            return m_questManager && m_questManager->isQuestActive(condition.target);
        case ConditionType::QuestCompleted:
            return m_questManager && m_questManager->isQuestCompleted(condition.target);
        case ConditionType::Level:
            return m_questManager && compareNumbers(m_questManager->getPlayerLevel(), condition.intValue, condition.op);
        case ConditionType::Gold:
            return m_inventory ? compareNumbers(m_inventory->getGold(), condition.intValue, condition.op)
                               : (m_questManager && compareNumbers(m_questManager->getPlayerGold(), condition.intValue, condition.op));
        case ConditionType::Reputation:
            return m_questManager && compareNumbers(m_questManager->getReputation(condition.target), condition.intValue, condition.op);
        default:
            return false;
    }
}

// =========================================================
// AUDIO
// =========================================================

void DialogueManager::playSound(const std::string& soundId) {
    if (m_onPlaySound) {
        m_onPlaySound(soundId);
    } else if (m_audioManager) {
        if (m_audioManager->isLoaded(soundId)) {
            m_audioManager->playSFX(soundId, 0.6f);
        } else {
            auto it = m_soundMap.find(soundId);
            if (it != m_soundMap.end()) {
                m_audioManager->loadSound(soundId, it->second);
                m_audioManager->playSFX(soundId, 0.6f);
            }
        }
    }
}

void DialogueManager::playMusic(const std::string& musicId) {
    if (m_onPlayMusic) {
        m_onPlayMusic(musicId);
    } else if (m_audioManager) {
        if (m_currentMusic == musicId && m_audioManager->isPlaying(musicId)) return;

        if (m_audioManager->isLoaded(musicId)) {
            m_audioManager->playMusic(musicId, 0.7f, true);
        } else {
            auto it = m_soundMap.find(musicId);
            if (it != m_soundMap.end()) {
                m_audioManager->loadMusic(musicId, it->second);
                m_audioManager->playMusic(musicId, 0.7f, true);
            }
        }
        m_currentMusic = musicId;
    }
}

void DialogueManager::stopMusic() {
    if (m_onStopMusic) {
        m_onStopMusic();
    } else if (m_audioManager && !m_currentMusic.empty()) {
        m_audioManager->stopMusic();
        m_currentMusic.clear();
    }
}

void DialogueManager::fadeMusic(float targetVolume, float duration) {
    if (m_audioManager && !m_currentMusic.empty()) {
        m_audioManager->fadeVolume(m_currentMusic, targetVolume, duration);
    }
}

// =========================================================
// UPDATE
// =========================================================

void DialogueManager::update(float dt) {
    if (m_state == State::Inactive || m_state == State::Paused || m_state == State::Finished || !m_currentNode) return;

    updatePortrait(dt);
    updateImages(dt);
    updateContinueIndicator(dt);

    if (m_state == State::Typing) {
        updateTyping(dt);
    }

    if (m_state == State::Waiting && m_autoAdvanceTimer > 0.f) {
        updateAutoAdvance(dt);
    }

    // Mettre Ã  jour l'effet de texte
    if (m_textEffect && !m_currentTextEffectId.empty()) {
        m_textEffect->update(dt);

        // Pour Typewriter, vÃ©rifier si terminÃ©
        if (m_currentTextEffectType == 1 &&
            m_textEffect->isFinished(m_currentTextEffectId) &&
            m_state == State::Typing) {
            finishTyping();
        }
    }
}

void DialogueManager::updateTyping(float dt) {
    // Pour Typewriter, on laisse TextEffect gÃ©rer
    if (m_currentTextEffectType == 1 && m_textEffect) {
        if (m_textEffect->isFinished(m_currentTextEffectId)) {
            finishTyping();
        }
        return;
    }

    // Typing manuel (si pas d'effet Typewriter)
    if (m_skipTyping) {
        m_displayText = m_currentText;
        m_currentCharIndex = (int)m_currentText.length();
        m_dialogueText.setString(m_displayText);
        finishTyping();
        return;
    }

    m_charTimer += dt;
    float delay = m_currentNode->textDelay > 0 ? m_currentNode->textDelay : m_style.typingSpeed;

    while (m_charTimer >= delay && m_currentCharIndex < (int)m_currentText.length()) {
        m_charTimer -= delay;
        m_displayText += m_currentText[m_currentCharIndex];
        m_currentCharIndex++;

        if (m_currentCharIndex == 1 || (m_currentCharIndex % 3 == 0)) {
            std::string soundId = m_currentNode->typeSound.empty() ?
                                  m_style.defaultTypeSound : m_currentNode->typeSound;
            if (!soundId.empty()) {
                playSound(soundId);
            }
        }
    }

    m_dialogueText.setString(m_displayText);

    if (m_currentCharIndex >= (int)m_currentText.length()) {
        finishTyping();
    }
}

void DialogueManager::updateAutoAdvance(float dt) {
    m_autoAdvanceTimer -= dt;
        if (m_autoAdvanceTimer <= 0.f && m_currentNode) {
            buildActiveChoices();
            if (!m_activeChoices.empty()) {
                m_state = State::Choosing;
                if (m_onChoices) m_onChoices(m_activeChoices);
                updateChoicePositions();
            } else {
                advanceToNext();
            }
        }
}

void DialogueManager::updatePortrait(float dt) {
    if (!m_currentPortrait || !m_currentPortrait->visible) return;

    if (m_portraitAnimSystem && m_portraitAnimationPlaying && !m_currentPortraitAnimation.empty()) {
        updatePortraitAnimationSystem(dt);
    }
    else if (m_currentPortrait->type == PortraitType::Animated && !m_currentPortrait->frames.empty()) {
        m_frameTimer += dt;
        if (m_frameTimer >= m_currentPortrait->animationSpeed) {
            m_frameTimer = 0.f;
            m_currentFrame = (m_currentFrame + 1) % m_currentPortrait->frames.size();
            if (m_currentPortrait->frames[m_currentFrame]) {
                m_portraitSprite->setTexture(*m_currentPortrait->frames[m_currentFrame]);
            }
        }
    }
}

void DialogueManager::updatePortraitAnimationSystem(float dt) {
    if (!m_portraitAnimSystem || !m_portraitSprite) return;

    m_portraitAnimSystem->update(dt, *m_portraitSprite);
    m_portraitAnimationTimer += dt;

    sf::Vector2f scale = m_portraitSprite->getScale();
    if (m_currentPortrait->flipX) scale.x = -std::abs(scale.x);
    if (m_currentPortrait->flipY) scale.y = -std::abs(scale.y);
    m_portraitSprite->setScale(scale);
    m_portraitSprite->setPosition(m_currentPortrait->position);
    m_portraitSprite->setColor(m_currentPortrait->color);

    if (m_portraitAnimSystem->isFinished()) {
        if (!m_currentPortrait->defaultAnimationId.empty() &&
            m_currentPortrait->defaultAnimationId != m_currentPortraitAnimation) {
            playPortraitAnim(m_currentPortrait->defaultAnimationId);
        } else {
            m_portraitAnimationPlaying = false;
        }
    }
}

void DialogueManager::updateImages(float dt) {
    (void)dt;
}

void DialogueManager::updateContinueIndicator(float dt) {
    m_continuePulse += dt * 3.f;
    float alpha = 0.3f + std::sin(m_continuePulse) * 0.3f;
    m_continueIndicator.setFillColor(sf::Color(255, 255, 255, (uint8_t)(alpha * 255)));
}

// =========================================================
// RENDU
// =========================================================

void DialogueManager::updateLayout() {
    sf::Vector2f boxPos = m_style.boxPosition;
    if (boxPos.x < 0.f || boxPos.y < 0.f) {
        boxPos.x = (m_lastViewSize.x - m_style.size.x) * 0.5f;
        boxPos.y = m_lastViewSize.y - m_style.size.y - 30.f;
    }

    m_dialogueBox.setSize(m_style.size);
    m_dialogueBox.setPosition(boxPos);

    m_speakerText.setPosition({
        boxPos.x + m_style.padding.x,
        boxPos.y + m_style.padding.y
    });
    m_speakerText.setCharacterSize(m_style.speakerFontSize);

    m_dialogueText.setPosition({
        boxPos.x + m_style.padding.x,
        boxPos.y + m_style.padding.y + static_cast<float>(m_style.speakerFontSize) + 10.f
    });
    m_dialogueText.setCharacterSize(m_style.textFontSize);

    m_continueIndicator.setPosition({
        boxPos.x + m_style.size.x - 30.f,
        boxPos.y + m_style.size.y - 30.f
    });
}

void DialogueManager::updateChoicePositions() {
    m_choiceTexts.clear();
    m_choiceBoxes.clear();
    m_choiceIcons.clear();

    if (!m_currentNode) return;
    sf::Font* font = m_style.font ? m_style.font : &getDummyFont();

    sf::Vector2f boxPos = m_dialogueBox.getPosition();
    float startY = boxPos.y + m_style.padding.y + static_cast<float>(m_style.speakerFontSize) + 50.f;
    float choiceHeight = 30.f;
    size_t visibleIdx = 0;

    for (size_t i = 0; i < m_activeChoices.size(); i++) {
        const auto& choice = m_activeChoices[i];

        float y = startY + static_cast<float>(visibleIdx) * choiceHeight;

        sf::Text text(*font, choice.text, m_style.choiceFontSize);
        text.setFillColor(choice.textColor);
        text.setPosition({boxPos.x + m_style.padding.x + 20.f, y});
        m_choiceTexts.push_back(text);

        sf::RectangleShape box({m_style.size.x - m_style.padding.x * 2.f - 20.f, choiceHeight - 4.f});
        box.setPosition({boxPos.x + m_style.padding.x + 15.f, y});
        box.setFillColor(sf::Color(20, 24, 36, 180));
        box.setOutlineThickness(1.f);
        box.setOutlineColor(m_style.choiceColor);
        m_choiceBoxes.push_back(box);

        if (!choice.icon.textureId.empty()) {
            sf::Texture* tex = getTexture(choice.icon.textureId);
            if (tex) {
                sf::Sprite sprite(*tex);
                sprite.setScale({0.5f, 0.5f});
                sprite.setPosition({boxPos.x + m_style.padding.x, y});
                m_choiceIcons.push_back(sprite);
            }
        }
        ++visibleIdx;
    }
}

void DialogueManager::render(sf::RenderWindow& window) {
    if (m_state == State::Inactive || m_state == State::Finished) return;

    sf::View savedView = window.getView();
    sf::View defView = window.getDefaultView();
    if (defView.getSize() != m_lastViewSize) {
        m_lastViewSize = defView.getSize();
        updateLayout();
        if (m_state == State::Choosing) updateChoicePositions();
    }
    window.setView(defView);

    window.draw(m_backgroundShape);

    for (auto& [id, sprite] : m_imageSprites) {
        auto it = m_images.find(id);
        if (it != m_images.end() && it->second.visible && sprite) {
            window.draw(*sprite);
        }
    }

    if (m_currentPortrait && m_currentPortrait->visible) {
        window.draw(*m_portraitSprite);
    }

    window.draw(m_dialogueBox);
    window.draw(m_speakerText);

    // Rendu du texte avec effet ou normal
    if (m_textEffect && !m_currentTextEffectId.empty() &&
        m_currentTextEffectType != 1) {
        m_textEffect->render(window);
    } else {
        window.draw(m_dialogueText);
    }

    if (m_state == State::Choosing) {
        for (size_t i = 0; i < m_choiceTexts.size(); i++) {
            if (i == (size_t)m_selectedChoice) {
                m_choiceBoxes[i].setOutlineColor(m_style.choiceSelectedColor);
            } else {
                m_choiceBoxes[i].setOutlineColor(m_style.choiceColor);
            }
            window.draw(m_choiceBoxes[i]);
            window.draw(m_choiceTexts[i]);
            if (i < m_choiceIcons.size()) {
                window.draw(m_choiceIcons[i]);
            }
        }
    }

    if (m_state == State::Waiting && m_autoAdvanceTimer <= 0.f && m_currentNode && (m_currentNode->choices.empty() || m_activeChoices.empty())) {
        window.draw(m_continueIndicator);
    }

    window.setView(savedView);
}

void DialogueManager::renderWithHUD(sf::RenderWindow& window) {
    render(window);
}

float DialogueManager::getTextProgress() const {
    if (m_currentText.empty()) return 1.f;
    return (float)m_currentCharIndex / (float)m_currentText.length();
}

const std::vector<DialogueChoice>& DialogueManager::getCurrentChoices() const {
    return m_currentNode ? m_activeChoices : m_emptyChoices;
}

// =========================================================
// DIALOGUE BUILDER IMPLEMENTATION
// =========================================================

DialogueBuilder::DialogueBuilder(DialogueManager& manager) : m_manager(&manager) {}

DialogueBuilder& DialogueBuilder::id(const std::string& id) {
    m_currentNode.id = id;
    return *this;
}

DialogueBuilder& DialogueBuilder::speaker(const std::string& speaker) {
    m_currentNode.speaker = speaker;
    return *this;
}

DialogueBuilder& DialogueBuilder::text(const std::string& text) {
    m_currentNode.text = text;
    return *this;
}

DialogueBuilder& DialogueBuilder::emotion(Emotion emotion) {
    m_currentNode.emotion = emotion;
    return *this;
}

DialogueBuilder& DialogueBuilder::next(const std::string& nodeId) {
    m_currentNode.nextNodes.push_back(nodeId);
    return *this;
}

DialogueBuilder& DialogueBuilder::choice(const std::string& choiceText, const std::string& nextNode) {
    DialogueChoice choice;
    choice.text = choiceText;
    choice.nextNodeId = nextNode;
    m_currentNode.choices.push_back(choice);
    return *this;
}

DialogueBuilder& DialogueBuilder::choiceWithIcon(const std::string& choiceText, const std::string& nextNode, const std::string& iconId) {
    DialogueChoice choice;
    choice.text = choiceText;
    choice.nextNodeId = nextNode;
    choice.icon.textureId = iconId;
    m_currentNode.choices.push_back(choice);
    return *this;
}

DialogueBuilder& DialogueBuilder::condition(ConditionType type, const std::string& target, int value) {
    m_currentNode.condition.type = type;
    m_currentNode.condition.target = target;
    m_currentNode.condition.intValue = value;
    return *this;
}

DialogueBuilder& DialogueBuilder::onEnter(ActionType type, const std::string& target, int value) {
    m_currentNode.onEnter.type = type;
    m_currentNode.onEnter.target = target;
    m_currentNode.onEnter.intValue = value;
    return *this;
}

DialogueBuilder& DialogueBuilder::onExit(ActionType type, const std::string& target, int value) {
    m_currentNode.onExit.type = type;
    m_currentNode.onExit.target = target;
    m_currentNode.onExit.intValue = value;
    return *this;
}

DialogueBuilder& DialogueBuilder::textDelay(float delay) {
    m_currentNode.textDelay = delay;
    return *this;
}

DialogueBuilder& DialogueBuilder::autoAdvance(float seconds) {
    m_currentNode.autoAdvance = seconds;
    return *this;
}

DialogueBuilder& DialogueBuilder::typeSound(const std::string& soundId) {
    m_currentNode.typeSound = soundId;
    return *this;
}

DialogueBuilder& DialogueBuilder::backgroundMusic(const std::string& musicId) {
    m_currentNode.backgroundMusic = musicId;
    return *this;
}

DialogueBuilder& DialogueBuilder::backgroundImage(const std::string& imageId) {
    m_currentNode.backgroundImage = imageId;
    return *this;
}

DialogueBuilder& DialogueBuilder::addImage(const ImageData& image) {
    m_currentNode.images.push_back(image);
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitAnimationId(const std::string& animationId) {
    m_currentNode.portraitAnimationId = animationId;
    return *this;
}

DialogueBuilder& DialogueBuilder::textEffect(int type, float speed) {
    m_currentNode.textEffectType = type;
    m_currentNode.textEffectSpeed = speed;
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitId(const std::string& id) {
    m_currentNode.portraitId = id;
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitTexture(const std::string& textureId) {
    m_buildingPortrait = true;
    m_currentPortrait.textureId = textureId;
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitAnimationFramesBasic(const std::vector<std::string>& frameIds, float speed) {
    m_buildingPortrait = true;
    m_currentPortrait.type = PortraitType::Animated;
    m_currentPortrait.frameTextureIds = frameIds;
    m_currentPortrait.animationSpeed = speed;
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitPosition(float x, float y) {
    m_buildingPortrait = true;
    m_currentPortrait.position = {x, y};
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitSize(float w, float h) {
    m_buildingPortrait = true;
    m_currentPortrait.size = {w, h};
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitEmotionTexture(Emotion emotion, const std::string& textureId) {
    m_buildingPortrait = true;
    m_currentPortrait.emotionTextureIds[emotion] = textureId;
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitAnimSpritesheet(const std::string& animId, const std::string& spriteSheetId,
                                                          int fw, int fh, int fc, float fps, int row, bool loop) {
    m_buildingAnimation = true;
    m_currentAnimation.id = animId;
    m_currentAnimation.type = "spritesheet";
    m_currentAnimation.spriteSheetId = spriteSheetId;
    m_currentAnimation.frameWidth = fw;
    m_currentAnimation.frameHeight = fh;
    m_currentAnimation.frameCount = fc;
    m_currentAnimation.fps = fps;
    m_currentAnimation.row = row;
    m_currentAnimation.loop = loop;
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitAnimFrames(const std::string& animId, const std::vector<std::string>& frameIds,
                                                      float fps, bool loop) {
    m_buildingAnimation = true;
    m_currentAnimation.id = animId;
    m_currentAnimation.type = "frames";
    m_currentAnimation.frameTextureIds = frameIds;
    m_currentAnimation.fps = fps;
    m_currentAnimation.loop = loop;
    return *this;
}

DialogueBuilder& DialogueBuilder::portraitDefaultAnim(const std::string& animId) {
    m_currentPortrait.defaultAnimationId = animId;
    return *this;
}

void DialogueBuilder::build() {
    if (m_manager) {
        m_manager->addNode(m_currentNode);
    }
    m_currentNode = DialogueNode();
}

void DialogueBuilder::buildPortrait() {
    if (m_manager && m_buildingPortrait) {
        if (m_currentPortrait.id.empty()) {
            m_currentPortrait.id = m_currentNode.id + "_portrait";
        }
        m_manager->addPortrait(m_currentPortrait);
        m_currentNode.portraitId = m_currentPortrait.id;
        m_currentPortrait = PortraitData();
        m_buildingPortrait = false;
    }
}

void DialogueBuilder::buildPortraitAnimation() {
    if (m_manager && m_buildingAnimation) {
        m_manager->addPortraitAnimation(m_currentPortrait.id, m_currentAnimation);
        m_currentAnimation = PortraitAnimationData();
        m_buildingAnimation = false;
    }
}

void DialogueBuilder::buildImage() {
    if (m_manager && m_buildingImage) {
        if (m_currentImage.textureId.empty()) {
            m_currentImage.textureId = m_currentNode.id + "_image";
        }
        m_manager->addImage(m_currentImage.textureId, m_currentImage);
        m_currentNode.images.push_back(m_currentImage);
        m_currentImage = ImageData();
        m_buildingImage = false;
    }
}
// =========================================================
// NOUVELLES MÃ‰THODES D'API DIRECTE (Ã  ajouter Ã  la fin du .cpp)
// =========================================================

// =========================================================
// DialogueNode::addChoice (mÃ©thode de confort)
// =========================================================
DialogueNode& DialogueNode::addChoice(const std::string& choiceText, const std::string& nextNodeId) {
    DialogueChoice choice;
    choice.text = choiceText;
    choice.nextNodeId = nextNodeId;
    choices.push_back(choice);
    return *this;
}

// =========================================================
// CRÃ‰ATION DE DIALOGUES
// =========================================================
void DialogueManager::createDialogue(const std::string& id) {
    DialogueNode node;
    node.id = id;
    m_nodes[id] = node;
}

void DialogueManager::deleteDialogue(const std::string& id) {
    if (m_rootNodeId == id) m_rootNodeId.clear();
    if (m_currentNodeId == id && m_currentNode) stopDialogue();
    m_nodes.erase(id);
}

// =========================================================
// CONFIGURATION D'UN NÅ’UD DE DIALOGUE
// =========================================================
void DialogueManager::setDialogueSpeaker(const std::string& nodeId, const std::string& speaker) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.speaker = speaker;
}

void DialogueManager::setDialogueText(const std::string& nodeId, const std::string& text) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.text = text;
}

void DialogueManager::setDialogueEmotion(const std::string& nodeId, Emotion emotion) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.emotion = emotion;
}

void DialogueManager::setDialogueTextDelay(const std::string& nodeId, float delay) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.textDelay = delay;
}

void DialogueManager::setDialogueAutoAdvance(const std::string& nodeId, float seconds) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.autoAdvance = seconds;
}

void DialogueManager::setDialogueTypeSound(const std::string& nodeId, const std::string& soundId) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.typeSound = soundId;
}

void DialogueManager::setDialogueBackgroundMusic(const std::string& nodeId, const std::string& musicId) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.backgroundMusic = musicId;
}

void DialogueManager::setDialoguePortrait(const std::string& nodeId, const std::string& portraitId) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.portraitId = portraitId;
}

void DialogueManager::setDialoguePortraitAnimation(const std::string& nodeId, const std::string& animationId) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.portraitAnimationId = animationId;
}

void DialogueManager::setDialogueTextEffect(const std::string& nodeId, int effectType, float speed) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) {
        it->second.textEffectType = effectType;
        it->second.textEffectSpeed = speed;
    }
}

// =========================================================
// AJOUT DE CHOIX
// =========================================================
void DialogueManager::addDialogueChoice(const std::string& nodeId, const std::string& choiceText, const std::string& nextNodeId) {
    auto it = m_nodes.find(nodeId);
    if (it == m_nodes.end()) return;

    DialogueChoice choice;
    choice.text = choiceText;
    choice.nextNodeId = nextNodeId;
    it->second.choices.push_back(choice);
}

void DialogueManager::addDialogueChoiceWithIcon(const std::string& nodeId, const std::string& choiceText,
                                                 const std::string& nextNodeId, const std::string& iconId) {
    auto it = m_nodes.find(nodeId);
    if (it == m_nodes.end()) return;

    DialogueChoice choice;
    choice.text = choiceText;
    choice.nextNodeId = nextNodeId;
    choice.icon.textureId = iconId;
    it->second.choices.push_back(choice);
}

void DialogueManager::addDialogueChoiceWithCondition(const std::string& nodeId, const std::string& choiceText,
                                                      const std::string& nextNodeId, const Condition& condition) {
    auto it = m_nodes.find(nodeId);
    if (it == m_nodes.end()) return;

    DialogueChoice choice;
    choice.text = choiceText;
    choice.nextNodeId = nextNodeId;
    choice.condition = condition;
    it->second.choices.push_back(choice);
}

// =========================================================
// AJOUT DE PROCHAIN NÅ’UD
// =========================================================
void DialogueManager::addNextNode(const std::string& nodeId, const std::string& nextNodeId) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.nextNodes.push_back(nextNodeId);
}

// =========================================================
// AJOUT D'IMAGE
// =========================================================
void DialogueManager::addDialogueImage(const std::string& nodeId, const ImageData& image) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.images.push_back(image);
}

// =========================================================
// CONDITIONS ET ACTIONS
// =========================================================
void DialogueManager::setDialogueCondition(const std::string& nodeId, const Condition& condition) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.condition = condition;
}

void DialogueManager::setDialogueOnEnter(const std::string& nodeId, const Action& action) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.onEnter = action;
}

void DialogueManager::setDialogueOnExit(const std::string& nodeId, const Action& action) {
    auto it = m_nodes.find(nodeId);
    if (it != m_nodes.end()) it->second.onExit = action;
}

// =========================================================
// CRÃ‰ATION DE PORTRAITS
// =========================================================
void DialogueManager::createPortrait(const std::string& id) {
    PortraitData portrait;
    portrait.id = id;
    m_portraits[id] = portrait;
}

void DialogueManager::setPortraitTextureDirect(const std::string& portraitId, const std::string& textureId) {
    auto it = m_portraits.find(portraitId);
    if (it != m_portraits.end()) {
        it->second.textureId = textureId;
        loadTextureFromManager(it->second.texture, textureId);
    }
}

void DialogueManager::setPortraitEmotionTextureDirect(const std::string& portraitId, Emotion emotion, const std::string& textureId) {
    auto it = m_portraits.find(portraitId);
    if (it != m_portraits.end()) {
        it->second.emotionTextureIds[emotion] = textureId;
        loadTextureFromManager(it->second.emotionTextures[emotion], textureId);
    }
}

void DialogueManager::setPortraitPositionDirect(const std::string& portraitId, float x, float y) {
    auto it = m_portraits.find(portraitId);
    if (it != m_portraits.end()) it->second.position = {x, y};
}

void DialogueManager::setPortraitSizeDirect(const std::string& portraitId, float w, float h) {
    auto it = m_portraits.find(portraitId);
    if (it != m_portraits.end()) it->second.size = {w, h};
}

void DialogueManager::setPortraitColorDirect(const std::string& portraitId, const sf::Color& color) {
    auto it = m_portraits.find(portraitId);
    if (it != m_portraits.end()) it->second.color = color;
}

void DialogueManager::setPortraitDefaultEmotion(const std::string& portraitId, Emotion emotion) {
    auto it = m_portraits.find(portraitId);
    if (it != m_portraits.end()) it->second.defaultEmotion = emotion;
}

// =========================================================
// CRÃ‰ATION D'IMAGES
// =========================================================
void DialogueManager::createImage(const std::string& id) {
    ImageData image;
    image.textureId = id;
    m_images[id] = image;
    createSpriteFromImage(m_images[id]);
}

void DialogueManager::setImageTexture(const std::string& imageId, const std::string& textureId) {
    auto it = m_images.find(imageId);
    if (it != m_images.end()) {
        it->second.textureId = textureId;
        it->second.texture = getTexture(textureId);
        createSpriteFromImage(it->second);
    }
}

void DialogueManager::setImagePositionDirect(const std::string& imageId, float x, float y) {
    auto it = m_images.find(imageId);
    if (it != m_images.end()) {
        it->second.position = {x, y};
        createSpriteFromImage(it->second);
    }
}

void DialogueManager::setImageSizeDirect(const std::string& imageId, float w, float h) {
    auto it = m_images.find(imageId);
    if (it != m_images.end()) {
        it->second.size = {w, h};
        createSpriteFromImage(it->second);
    }
}

void DialogueManager::setImageColorDirect(const std::string& imageId, const sf::Color& color) {
    auto it = m_images.find(imageId);
    if (it != m_images.end()) {
        it->second.color = color;
        auto sit = m_imageSprites.find(imageId);
        if (sit != m_imageSprites.end() && sit->second) {
            sit->second->setColor(color);
        }
    }
}

void DialogueManager::setImageDuration(const std::string& imageId, float seconds) {
    auto it = m_images.find(imageId);
    if (it != m_images.end()) it->second.duration = seconds;
}

// =========================================================
// ACTIONS DIRECTES
// =========================================================
void DialogueManager::showImageNow(const std::string& imageId) {
    showImage(imageId);
}

void DialogueManager::hideImageNow(const std::string& imageId) {
    hideImage(imageId);
}

void DialogueManager::setBackgroundNow(const std::string& textureId) {
    setBackground(textureId);
}

void DialogueManager::playMusicNow(const std::string& musicId) {
    playMusic(musicId);
}

void DialogueManager::stopMusicNow() {
    stopMusic();
}

// =========================================================
// VÃ‰RIFICATIONS
// =========================================================
bool DialogueManager::hasDialogue(const std::string& id) const {
    return m_nodes.find(id) != m_nodes.end();
}

bool DialogueManager::hasPortrait(const std::string& id) const {
    return m_portraits.find(id) != m_portraits.end();
}

bool DialogueManager::hasImage(const std::string& id) const {
    return m_images.find(id) != m_images.end();
}

} // namespace Dialogue
} // namespace win