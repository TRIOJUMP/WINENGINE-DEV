// win/Gameplay/LightNovelSystem.cpp
#include "win/Gameplay/LightNovelSystem.hpp"

#include "win/Audio/AudioManager.hpp"
#include "win/Resources/ResourceManager.hpp"
#include "win/Core/TimerManager.hpp"
#include "win/Input/InputManager.hpp"
#include "win/Utils/SaveManager.hpp"
#include "win/Utils/Logger.hpp"

#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace win {
namespace Gameplay {

// ================================================================
//  CONVERSION DES SÉQUENCES D'ÉCHAPPEMENT
// ================================================================
static std::string convertEscapeSequences(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '\\' && i + 1 < input.size()) {
            char next = input[i + 1];
            if (next == 'n') { out += '\n'; ++i; continue; }
            if (next == 't') { out += '\t'; ++i; continue; }
        }
        out += input[i];
    }
    return out;
}

// ================================================================
//  CONSTRUCTEUR
// ================================================================
LightNovelSystem::LightNovelSystem()
    : m_bgCurrent(getDummyTexture()),
      m_bgNext(getDummyTexture()),
      m_boxTextSprite(getDummyTexture()),
      m_boxNameSprite(getDummyTexture()),
      m_choiceSpriteNormal(getDummyTexture()),
      m_choiceSpriteHover(getDummyTexture())
{
    m_bgCurrentValid = false;
    m_bgNextValid = false;
    m_boxTextValid = false;
    m_boxNameValid = false;
    m_choiceSpritesValid = false;
}

// ================================================================
//  WORD WRAP
// ================================================================
std::string LightNovelSystem::wrapText(const std::string& text, float maxW) const {
    if (maxW >= 99999.f) return text;
    if (text.empty() || !m_res || m_cfg.fontId.empty()) return text;

    sf::Font& font = m_res->getFont(m_cfg.fontId);
    const unsigned int sz = m_cfg.fontSize;

    std::string result;
    std::string currentLine;
    std::string word;

    auto stripTags = [](const std::string& s) {
        std::string clean;
        bool inTag = false;
        for (char c : s) {
            if (c == '<') inTag = true;
            else if (c == '>') inTag = false;
            else if (!inTag) clean += c;
        }
        return clean;
    };

    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c == '\n') {
            if (!word.empty()) { currentLine += word; word.clear(); }
            result += currentLine + '\n';
            currentLine.clear();
        } else if (c == ' ' || c == '\t') {
            if (!word.empty()) { currentLine += word; word.clear(); }
            currentLine += c;
        } else if (c == '<') {
            std::string tag;
            while (i < text.size() && text[i] != '>') {
                tag += text[i];
                i++;
            }
            if (i < text.size() && text[i] == '>') tag += '>';
            word += tag;
        } else {
            word += c;
            std::string cleanCandidate = stripTags(currentLine + word);
            std::string measureStr;
            for (char m : cleanCandidate) {
                if (m == '\t') measureStr += "    ";
                else measureStr += m;
            }
            sf::Text tmp(font, sf::String::fromUtf8(measureStr.begin(), measureStr.end()), sz);
            if (tmp.getLocalBounds().size.x > maxW && !currentLine.empty()) {
                result += currentLine + '\n';
                currentLine.clear();
            }
        }
    }
    if (!word.empty()) currentLine += word;
    if (!currentLine.empty()) result += currentLine;

    return result;
}

// ================================================================
//  HELPERS
// ================================================================
LNScene* LightNovelSystem::curScene() {
    auto it = m_scenes.find(m_sceneId);
    return it != m_scenes.end() ? &it->second : nullptr;
}

const LNLine* LightNovelSystem::curLine() const {
    auto it = m_scenes.find(m_sceneId);
    if (it == m_scenes.end()) return nullptr;
    if (m_lineIdx < 0 || m_lineIdx >= static_cast<int>(it->second.lines.size())) return nullptr;
    return &it->second.lines[m_lineIdx];
}

std::string LightNovelSystem::lineKey(int idx) const {
    return m_sceneId + '_' + std::to_string(idx);
}

sf::Vector2f LightNovelSystem::slotPos(LNCharPos slot) const {
    float y = m_cfg.virtualSize.y * 0.65f;
    switch (slot) {
        case LNCharPos::Left:        return {m_cfg.virtualSize.x * 0.18f, y};
        case LNCharPos::CenterLeft:  return {m_cfg.virtualSize.x * 0.34f, y};
        case LNCharPos::Center:      return {m_cfg.virtualSize.x * 0.50f, y};
        case LNCharPos::CenterRight: return {m_cfg.virtualSize.x * 0.66f, y};
        case LNCharPos::Right:       return {m_cfg.virtualSize.x * 0.82f, y};
        default:                     return {m_cfg.virtualSize.x * 0.50f, y};
    }
}

// ================================================================
//  LOAD UI TEXTURES
// ================================================================
void LightNovelSystem::loadUITextures() {
    if (!m_res) return;

    if (m_res->hasTexture("ui_textbox")) {
        m_boxTextSprite.setTexture(m_res->getTexture("ui_textbox"), true);
        m_boxTextValid = true;
    } else {
        WIN_LOG_WARNING("Texture 'ui_textbox' not found. Using fallback rectangle.");
        m_boxTextValid = false;
    }

    if (m_res->hasTexture("ui_namebox")) {
        m_boxNameSprite.setTexture(m_res->getTexture("ui_namebox"), true);
        m_boxNameValid = true;
    } else {
        WIN_LOG_WARNING("Texture 'ui_namebox' not found. Using fallback rectangle.");
        m_boxNameValid = false;
    }

    if (m_res->hasTexture("choice_normal") && m_res->hasTexture("choice_hover")) {
        m_choiceSpriteNormal.setTexture(m_res->getTexture("choice_normal"), true);
        m_choiceSpriteHover.setTexture(m_res->getTexture("choice_hover"), true);
        m_choiceSpritesValid = true;
    } else {
        WIN_LOG_WARNING("Choice textures not found. Using fallback rectangles.");
        m_choiceSpritesValid = false;
    }
}

// ================================================================
//  UI SETTERS MANUELS
// ================================================================
void LightNovelSystem::setTextBoxTexture(const sf::Texture& texture) {
    m_boxTextSprite.setTexture(texture, true);
    m_boxTextValid = true;
}

void LightNovelSystem::setNameBoxTexture(const sf::Texture& texture) {
    m_boxNameSprite.setTexture(texture, true);
    m_boxNameValid = true;
}

void LightNovelSystem::setChoiceTextures(const sf::Texture& normal, const sf::Texture& hover) {
    m_choiceSpriteNormal.setTexture(normal, true);
    m_choiceSpriteHover.setTexture(hover, true);
    m_choiceSpritesValid = true;
}

void LightNovelSystem::setChoiceNormalTexture(const sf::Texture& texture) {
    m_choiceSpriteNormal.setTexture(texture, true);
    m_choiceSpritesValid = true;
}

void LightNovelSystem::setChoiceHoverTexture(const sf::Texture& texture) {
    m_choiceSpriteHover.setTexture(texture, true);
    m_choiceSpritesValid = true;
}

void LightNovelSystem::setTypingSound(const std::string& soundId) {
    m_typingSoundId = soundId;
    if (m_audio && !soundId.empty()) {
        m_textEffect.setTypeSound("main", *m_audio, soundId);
    }
}

void LightNovelSystem::setDefaultLineWrapWidth(float width) {
    m_cfg.defaultLineWrapWidth = width;
}

void LightNovelSystem::setNamePosition(float offsetX, float offsetY) {
    m_cfg.nameTextOffsetX = offsetX;
    m_cfg.nameTextOffsetY = offsetY;
}

void LightNovelSystem::setChoiceFontSize(unsigned int size) {
    m_cfg.choiceFontSize = size;
}

// ================================================================
//  INIT
// ================================================================
void LightNovelSystem::initialize(const LNConfig& cfg,
                                   ResourceManager& res,
                                   AudioManager& audio,
                                   TimerManager& timer,
                                   InputManager& input) {
    m_cfg   = cfg;
    m_res   = &res;
    m_audio = &audio;
    m_timer = &timer;
    m_input = &input;

    loadUITextures();

    m_flashRect.setPosition({0.f, 0.f});
    m_flashRect.setSize(cfg.virtualSize);
    m_flashRect.setFillColor(sf::Color::Transparent);

    m_state = LNState::Idle;
}

void LightNovelSystem::setSaveManager(SaveManager& save) {
    m_save = &save;
}

// ================================================================
//  CRÉATION DE SCÉNARIOS EN CODE
// ================================================================
void LightNovelSystem::addScene(const LNScene& scene) {
    m_scenes[scene.id] = scene;
}

void LightNovelSystem::addScene(const std::string& id, const std::vector<LNLine>& lines) {
    LNScene scene;
    scene.id = id;
    scene.lines = lines;
    m_scenes[id] = scene;
}

LNLine& LightNovelSystem::createLine(const std::string& speaker, const std::string& text) {
    static LNLine dummy;
    dummy = LNLine();
    dummy.speaker = speaker;
    dummy.text = text;
    return dummy;
}

LNLine::CharCmd& LightNovelSystem::createCharCmd(LNLine& line, const std::string& id,
                                                 LNCharPos pos, bool show,
                                                 const std::string& expression) {
    LNLine::CharCmd cmd;
    cmd.id = id;
    cmd.pos = pos;
    cmd.show = show;
    cmd.expression = expression;
    line.charCmds.push_back(cmd);
    return line.charCmds.back();
}

void LightNovelSystem::addChoice(LNLine& line, const std::string& text,
                                  const std::string& gotoLabel, const std::string& gotoScene) {
    LNChoice choice;
    choice.text = text;
    choice.gotoLabel = gotoLabel;
    choice.gotoScene = gotoScene;
    line.choices.push_back(choice);
    line.isChoice = true;
}

void LightNovelSystem::removeScene(const std::string& id) {
    m_scenes.erase(id);
}

void LightNovelSystem::clearScenes() {
    m_scenes.clear();
}

// ================================================================
//  LOAD CONTENT
// ================================================================
void LightNovelSystem::addCharacter(const LNCharDef& def) {
    m_charDefs[def.id] = def;
}

void LightNovelSystem::loadScenesFromJson(const nlohmann::json& j) {
    if (j.is_array()) {
        for (const auto& js : j) {
            LNScene s = LNScene::fromJson(js);
            m_scenes[s.id] = s;
        }
    } else if (j.is_object()) {
        LNScene s = LNScene::fromJson(j);
        m_scenes[s.id] = s;
    }
}

bool LightNovelSystem::loadFromFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        WIN_LOG_ERROR("Cannot open file: " + path);
        return false;
    }
    nlohmann::json j;
    try {
        file >> j;
        loadContentFromJson(j);
        WIN_LOG_INFO("Loaded " + std::to_string(m_scenes.size()) + " scenes from " + path);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to parse JSON: " + std::string(e.what()));
        return false;
    }
}

bool LightNovelSystem::saveToFile(const std::string& path) const {
    nlohmann::json j = nlohmann::json::array();
    for (const auto& [id, scene] : m_scenes) {
        j.push_back(scene.toJson());
    }
    std::ofstream file(path);
    if (!file.is_open()) return false;
    file << j.dump(4);
    return true;
}

// ================================================================
//  START SCENE
// ================================================================
void LightNovelSystem::startScene(const std::string& sceneId, int startLine) {
    m_sceneId = sceneId;
    m_lineIdx = startLine;
    m_hasSnap = false;
    m_jumpDepth = 0;
    m_state = LNState::Typing;

    if (m_cbSceneStart) m_cbSceneStart(m_sceneId);

    LNScene* scene = curScene();
    if (scene && startLine >= 0 && startLine < static_cast<int>(scene->lines.size())) {
        applyLine(scene->lines[startLine]);
    } else {
        m_state = LNState::Finished;
        if (m_cbFinished) m_cbFinished();
    }
}

void LightNovelSystem::nextLine() {
    advance();
}

// ================================================================
//  APPLY LINE
// ================================================================
void LightNovelSystem::applyLine(const LNLine& line) {
    if (m_jumpDepth > 64) {
        WIN_LOG_ERROR("LightNovel: boucle de goto detectee dans la scene " + m_sceneId);
        m_jumpDepth = 0;
        endScene();
        return;
    }
    struct DepthGuard { int& d; explicit DepthGuard(int& x) : d(x) { ++d; } ~DepthGuard() { if (d > 0) --d; } } depthGuard(m_jumpDepth);

    if (!m_restoring && !evalCondition(line.condition)) {
        LNScene* sc = curScene();
        if (!sc) return;
        // boucle (et non recursion) : une longue suite de lignes ecartees n'est pas une boucle infinie
        do { ++m_lineIdx; }
        while (m_lineIdx < static_cast<int>(sc->lines.size()) && !evalCondition(sc->lines[m_lineIdx].condition));
        if (m_lineIdx >= static_cast<int>(sc->lines.size())) endScene();
        else applyLine(sc->lines[m_lineIdx]);
        return;
    }
    if (!line.gotoScene.empty()) { jumpScene(line.gotoScene); return; }
    if (!line.gotoLabel.empty()) { jumpLabel(line.gotoLabel); return; }

    pushRollback();

    if (!m_restoring) {
        if (!line.actionType.empty()) runAction(line.actionType + ":" + line.actionParam);
        for (const auto& a : line.actions) runAction(a);
        if (!line.text.empty()) {
            std::string shown = line.speaker;
            auto dn = m_charDefs.find(line.speaker);
            if (dn != m_charDefs.end() && !dn->second.name.empty()) shown = dn->second.name;
            m_backlog.push_back({shown, interpolate(convertEscapeSequences(line.text)), false});
            if (m_backlog.size() > 200) m_backlog.erase(m_backlog.begin());
        }
    }

    if (!m_restoring && !line.playSoundId.empty() && m_audio)
        m_audio->playSFX(line.playSoundId);
    if (!m_restoring && !line.playMusicId.empty() && m_audio) {
        m_audio->playMusic(line.playMusicId);
        m_currentMusicId = line.playMusicId;
    }
    if (!line.bgTextureId.empty()) setBackground(line.bgTextureId, line.bgFadeDur);

    if (!m_restoring) { for (const auto& cmd : line.charCmds) applyCharCmd(cmd); }

    if (m_timer && (m_cfg.autoFocusSpeaker || m_cfg.autoGrayOutOthers)) {
        for (auto& [id, ch] : m_chars) {
            bool isSpeaker = (id == line.speaker);
            if (line.speaker.empty()) isSpeaker = false;

            float targetScale = m_charDefs[id].scale;
            sf::Color targetColor = sf::Color::White;

            if (m_cfg.autoFocusSpeaker && isSpeaker) {
                targetScale *= m_cfg.focusScaleMultiplier;
            }
            if (m_cfg.autoGrayOutOthers && !isSpeaker && !line.speaker.empty()) {
                targetColor = m_cfg.unfocusedColor;
            } else if (line.speaker.empty()) {
                targetColor = sf::Color::White;
            }

            if (ch.isFocused != isSpeaker || ch.currentColor != targetColor) {
                ch.isFocused = isSpeaker;

                std::string timerName = "ln_focus_" + id;
                float startScaleX = std::abs(ch.sprite.getScale().x);
                sf::Color startColor = ch.currentColor;

                m_timer->addEasingTimer(timerName, m_cfg.focusTransitionDuration,
                    [this, alive = m_alive, id, startScaleX, targetScale, startColor, targetColor](float progress) {
                if (!*alive) return;
                        auto it = m_chars.find(id);
                        if (it != m_chars.end()) {
                            float currentScale = startScaleX + (targetScale - startScaleX) * progress;
                            it->second.sprite.setScale({it->second.flip ? -currentScale : currentScale, currentScale});

                            uint8_t r = startColor.r + (targetColor.r - startColor.r) * progress;
                            uint8_t g = startColor.g + (targetColor.g - startColor.g) * progress;
                            uint8_t b = startColor.b + (targetColor.b - startColor.b) * progress;
                            it->second.currentColor = sf::Color(r, g, b, 255);

                            it->second.sprite.setColor(sf::Color(r, g, b, (uint8_t)it->second.currentAlpha));
                        }
                    },
                    nullptr,
                    [](float t) { return t * (2 - t); }
                );
            }
        }
    }

    if (m_res && !m_cfg.fontId.empty()) {
        sf::Font& font = m_res->getFont(m_cfg.fontId);

        // ---- AFFICHAGE DU NOM (avec offsets globaux + par ligne) ----
        if (!line.speaker.empty()) {
            sf::Vector2f namePos = m_cfg.nameBoxPos + sf::Vector2f(m_cfg.paddingX, m_cfg.paddingY);
            namePos.x += m_cfg.nameTextOffsetX + line.nameOffsetX;   // global + offset par ligne
            namePos.y += m_cfg.nameTextOffsetY + line.nameOffsetY;
            m_textEffect.addText(
                "name",
                (m_charDefs.count(line.speaker) && !m_charDefs[line.speaker].name.empty()) ? m_charDefs[line.speaker].name : line.speaker,
                font,
                m_cfg.nameFontSize,
                sf::Color::White,
                namePos
            );

            auto defIt = m_charDefs.find(line.speaker);
            if (defIt != m_charDefs.end()) {
                m_textEffect.setColor("name", defIt->second.nameColor);
            }
        } else {
            m_textEffect.removeText("name");
        }

        // ---- TEXTE PRINCIPAL ----
        std::string convertedText = interpolate(convertEscapeSequences(line.text));

        float maxW;
        if (line.lineWrapWidthOverride == -1.f) {
            maxW = 99999.f;
        } else if (line.lineWrapWidthOverride > 0.f) {
            maxW = line.lineWrapWidthOverride;
        } else if (m_cfg.defaultLineWrapWidth == -1.f) {
            maxW = 99999.f;
        } else if (m_cfg.defaultLineWrapWidth > 0.f) {
            maxW = m_cfg.defaultLineWrapWidth;
        } else {
            maxW = m_cfg.textBoxSize.x - m_cfg.paddingX * 2.f;
        }

        std::string wrapped = wrapText(convertedText, maxW);

        sf::Vector2f textPos = m_cfg.textBoxPos + sf::Vector2f(m_cfg.paddingX, m_cfg.paddingY);
        textPos.x += line.textOffsetX;
        textPos.y += line.textOffsetY;

        m_textEffect.addText(
            "main",
            wrapped,
            font,
            m_cfg.fontSize,
            sf::Color::White,
            textPos,
            win::Effects::TextEffectType::Typewriter
        );

        m_textEffect.setLineWrap("main", -1, false);

        float speed = (line.textSpeed > 0.f) ? line.textSpeed
                   : (m_cfg.skipMode ? m_cfg.fastTextSpeed : m_cfg.textSpeed);
        m_textEffect.setTypeDelay("main", speed);

        std::string soundToUse = m_typingSoundId;
        if (!line.typingSoundId.empty()) {
            soundToUse = line.typingSoundId;
        } else {
            auto defItSound = m_charDefs.find(line.speaker);
            if (defItSound != m_charDefs.end() && !defItSound->second.typingSoundId.empty()) {
                soundToUse = defItSound->second.typingSoundId;
            }
        }
        if (m_audio && !soundToUse.empty()) {
            m_textEffect.setTypeSound("main", *m_audio, soundToUse);
        }
    }

    m_state = LNState::Typing;
    m_autoTimer = 0.f;
    m_curSnapshot = saveState();
    m_hasSnap = true;
}

void LightNovelSystem::finishTypewriter() {
    m_textEffect.setType("main", win::Effects::TextEffectType::None);
    enterWaitState();
}

void LightNovelSystem::enterWaitState() {
    const LNLine* line = curLine();
    if (line && line->isChoice) {
        buildChoices();
        if (!m_visibleChoices.empty()) {
            m_state = LNState::Choice;
            m_selectedChoice = 0;
            m_hovered = -1;
            return;
        }
    }
    m_state = LNState::WaitInput;
}

void LightNovelSystem::buildChoices() {
    m_visibleChoices.clear();
    const LNLine* line = curLine();
    if (!line) return;
    for (size_t i = 0; i < line->choices.size(); ++i)
        if (evalCondition(line->choices[i].condition)) m_visibleChoices.push_back(static_cast<int>(i));
}

void LightNovelSystem::selectNextChoice() {
    if (m_state != LNState::Choice || m_visibleChoices.empty()) return;
    m_selectedChoice = (m_selectedChoice + 1) % static_cast<int>(m_visibleChoices.size());
    m_hovered = -1;
}

void LightNovelSystem::selectPreviousChoice() {
    if (m_state != LNState::Choice || m_visibleChoices.empty()) return;
    int n = static_cast<int>(m_visibleChoices.size());
    m_selectedChoice = (m_selectedChoice - 1 + n) % n;
    m_hovered = -1;
}

std::vector<std::string> LightNovelSystem::getVisibleChoiceTexts() const {
    std::vector<std::string> out;
    const LNLine* line = curLine();
    if (!line) return out;
    for (int i : m_visibleChoices) out.push_back(interpolate(line->choices[i].text));
    return out;
}

void LightNovelSystem::endScene() {
    m_state = LNState::Finished;
    if (m_cbSceneEnd) m_cbSceneEnd(m_sceneId);
    if (m_cbFinished) m_cbFinished();
}

bool LightNovelSystem::evalCondition(const std::string& expr) const {
    if (expr.empty()) return true;
    auto trim = [](std::string s) {
        size_t a = s.find_first_not_of(" 	"), b = s.find_last_not_of(" 	");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    size_t start = 0;
    while (start <= expr.size()) {
        size_t e = expr.find("&&", start);
        std::string term = trim(expr.substr(start, e == std::string::npos ? std::string::npos : e - start));
        if (!term.empty()) {
            static const char* ops[] = {">=", "<=", "==", "!=", ">", "<"};
            bool done = false, ok = true;
            for (const char* op : ops) {
                size_t p = term.find(op);
                if (p == std::string::npos) continue;
                std::string name = trim(term.substr(0, p));
                std::string val = trim(term.substr(p + std::string(op).size()));
                auto it = m_vars.find(name);
                long a = it != m_vars.end() ? it->second : 0;
                long b = std::strtol(val.c_str(), nullptr, 10);
                std::string o = op;
                ok = o == ">=" ? a >= b : o == "<=" ? a <= b : o == "==" ? a == b : o == "!=" ? a != b : o == ">" ? a > b : a < b;
                done = true;
                break;
            }
            if (!done) {
                bool neg = term[0] == '!';
                std::string name = neg ? trim(term.substr(1)) : term;
                bool v = getFlag(name);
                ok = neg ? !v : v;
            }
            if (!ok) return false;
        }
        if (e == std::string::npos) break;
        start = e + 2;
    }
    return true;
}

void LightNovelSystem::runAction(const std::string& spec) {
    if (spec.empty() || spec == ":") return;
    size_t p = spec.find(':');
    std::string type = spec.substr(0, p);
    std::string param = p == std::string::npos ? "" : spec.substr(p + 1);
    auto split = [&](char sep, std::string& a, std::string& b) {
        size_t q = param.find(sep);
        a = param.substr(0, q);
        b = q == std::string::npos ? "" : param.substr(q + 1);
    };
    std::string a, b;
    if (type == "setFlag") m_flags[param] = true;
    else if (type == "clearFlag") m_flags[param] = false;
    else if (type == "toggleFlag") m_flags[param] = !getFlag(param);
    else if (type == "setVar") { split('=', a, b); m_vars[a] = static_cast<int>(std::strtol(b.c_str(), nullptr, 10)); }
    else if (type == "addVar") { split('=', a, b); m_vars[a] += static_cast<int>(std::strtol(b.c_str(), nullptr, 10)); }
    else if (type == "setStr") { split('=', a, b); m_strs[a] = b; }
    else if (type == "flash") {
        int r = 255, g = 255, bl = 255, al = 200; float d = 0.5f;
        std::sscanf(param.c_str(), "%d,%d,%d,%d,%f", &r, &g, &bl, &al, &d);
        flash(sf::Color(static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(bl), static_cast<std::uint8_t>(al)), d);
    }
    else if (type == "event") { if (m_cbEvent) m_cbEvent(param); }
    else WIN_LOG_WARNING("LightNovel: action inconnue: " + spec);
}

std::string LightNovelSystem::interpolate(const std::string& text) const {
    if (text.find('{') == std::string::npos) return text;
    std::string out;
    size_t i = 0;
    while (i < text.size()) {
        if (text[i] == '{') {
            size_t e = text.find('}', i + 1);
            if (e != std::string::npos) {
                std::string key = text.substr(i + 1, e - i - 1);
                auto s = m_strs.find(key);
                auto v = m_vars.find(key);
                if (s != m_strs.end()) { out += s->second; i = e + 1; continue; }
                if (v != m_vars.end()) { out += std::to_string(v->second); i = e + 1; continue; }
            }
        }
        out += text[i++];
    }
    return out;
}

LNScene& LightNovelSystem::createScene(const std::string& id) {
    LNScene& s = m_scenes[id];
    s.id = id;
    return s;
}

LNLine& LightNovelSystem::addLine(const std::string& sceneId, const std::string& speaker, const std::string& text) {
    LNScene& s = createScene(sceneId);
    s.lines.emplace_back();
    s.lines.back().speaker = speaker;
    s.lines.back().text = text;
    return s.lines.back();
}

void LightNovelSystem::loadCharactersFromJson(const nlohmann::json& j) {
    if (j.is_array()) { for (const auto& jc : j) addCharacter(LNCharDef::fromJson(jc)); }
    else if (j.is_object()) addCharacter(LNCharDef::fromJson(j));
}

void LightNovelSystem::loadContentFromJson(const nlohmann::json& j) {
    if (j.is_object() && (j.contains("characters") || j.contains("scenes"))) {
        if (j.contains("characters")) loadCharactersFromJson(j["characters"]);
        if (j.contains("scenes")) loadScenesFromJson(j["scenes"]);
    } else {
        loadScenesFromJson(j);
    }
}

nlohmann::json LightNovelSystem::saveReadState() const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& [k, v] : m_readLines) if (v) arr.push_back(k);
    return arr;
}

void LightNovelSystem::loadReadState(const nlohmann::json& j) {
    if (!j.is_array()) return;
    for (const auto& k : j) if (k.is_string()) m_readLines[k.get<std::string>()] = true;
}

void LightNovelSystem::advance() {
    if (m_state == LNState::Finished || m_state == LNState::Idle) return;
    LNScene* scene = curScene();
    if (!scene) {
        m_state = LNState::Finished;
        if (m_cbFinished) m_cbFinished();
        return;
    }
    m_readLines[lineKey(m_lineIdx)] = true;
    m_history.push_back(lineKey(m_lineIdx));
    ++m_lineIdx;
    if (m_lineIdx >= static_cast<int>(scene->lines.size())) { endScene(); return; }
    applyLine(scene->lines[m_lineIdx]);
}

void LightNovelSystem::applyChoice(int idx) {
    const LNLine* line = curLine();
    if (m_state != LNState::Choice || !line || !line->isChoice) return;
    if (idx < 0 || idx >= static_cast<int>(m_visibleChoices.size())) return;

    const LNChoice choice = line->choices[m_visibleChoices[idx]];
    m_readLines[lineKey(m_lineIdx)] = true;
    m_backlog.push_back({"", "> " + interpolate(choice.text), true});
    if (m_backlog.size() > 200) m_backlog.erase(m_backlog.begin());
    for (const auto& a : choice.actions) runAction(a);
    if (m_cbChoice) m_cbChoice(m_visibleChoices[idx], choice);
    m_hovered = -1;

    if (!choice.gotoScene.empty()) jumpScene(choice.gotoScene);
    else if (!choice.gotoLabel.empty()) jumpLabel(choice.gotoLabel);
    else advance();
}

void LightNovelSystem::jumpLabel(const std::string& lbl) {
    LNScene* scene = curScene();
    if (!scene) return;
    for (size_t i = 0; i < scene->lines.size(); ++i) {
        if (scene->lines[i].label == lbl) {
            m_lineIdx = static_cast<int>(i);
            applyLine(scene->lines[m_lineIdx]);
            return;
        }
    }
    WIN_LOG_ERROR("LightNovel: label introuvable: " + lbl);
    advance();
}

void LightNovelSystem::jumpScene(const std::string& id) {
    if (m_scenes.find(id) == m_scenes.end()) {
        WIN_LOG_ERROR("LightNovel: scene introuvable: " + id);
        advance();
        return;
    }
    if (m_cbSceneEnd && !m_sceneId.empty()) m_cbSceneEnd(m_sceneId);
    m_sceneId = id;
    m_lineIdx = 0;
    if (m_cbSceneStart) m_cbSceneStart(m_sceneId);
    LNScene* scene = curScene();
    if (scene && !scene->lines.empty()) applyLine(scene->lines[0]);
    else { m_state = LNState::Finished; if (m_cbFinished) m_cbFinished(); }
}

// ================================================================
//  BACKGROUND / CHARACTERS
// ================================================================
void LightNovelSystem::setBackground(const std::string& texId, float dur) {
    if (!m_res || texId.empty()) return;
    m_currentBgId = texId;

    sf::Texture& tex = m_res->getTexture(texId);
    sf::Sprite newBg(tex);

    const sf::FloatRect bounds = newBg.getLocalBounds();
    if (bounds.size.x > 0.f && bounds.size.y > 0.f) {
        newBg.setScale({
            m_cfg.virtualSize.x / bounds.size.x,
            m_cfg.virtualSize.y / bounds.size.y
        });
        newBg.setOrigin({bounds.size.x / 2.f, bounds.size.y / 2.f});
    }
    newBg.setPosition({m_cfg.virtualSize.x / 2.f, m_cfg.virtualSize.y / 2.f});

    if (dur <= 0.f || !m_bgCurrentValid) {
        m_bgCurrent = newBg;
        m_bgCurrentValid = true;
        m_bgNextValid = false;
        m_bgFading = false;
    } else {
        m_bgNext = newBg;
        m_bgNextValid = true;
        m_bgNext.setColor(sf::Color(255, 255, 255, 0));
        m_bgFadeT = 0.f;
        m_bgFadeDur = dur;
        m_bgFading = true;
    }
}

// ================================================================
//  APPLY CHAR CMD (avec customX/Y qui s'ajoutent au slot)
// ================================================================
void LightNovelSystem::applyCharCmd(const LNLine::CharCmd& cmd) {
    auto defIt = m_charDefs.find(cmd.id);
    if (defIt == m_charDefs.end()) {
        WIN_LOG_WARNING("Personnage non defini: " + cmd.id);
        return;
    }
    const auto& def = defIt->second;

    if (cmd.hide) {
        auto it = m_chars.find(cmd.id);
        if (it != m_chars.end()) {
            it->second.fadeFromAlpha = it->second.currentAlpha;
            it->second.targetAlpha = 0.f;
            it->second.isFading = true;
            it->second.fadeDuration = (cmd.fadeDuration > 0.f) ? cmd.fadeDuration : def.fadeDuration;
            it->second.fadeElapsed = 0.f;
        }
        return;
    }

    std::string texId;
    auto exprIt = def.expressions.find(cmd.expression);
    if (exprIt != def.expressions.end()) {
        texId = exprIt->second;
    } else if (!def.expressions.empty()) {
        texId = def.expressions.begin()->second;
    }

    auto& activeChar = m_chars[cmd.id];
    activeChar.id = cmd.id;
    activeChar.currentExpression = cmd.expression;
    activeChar.slot = cmd.pos;
    activeChar.flip = cmd.flip;

    if (!texId.empty() && m_res) {
        if (m_res->hasTexture(texId)) {
            sf::Texture& tex = m_res->getTexture(texId);
            activeChar.sprite.setTexture(tex, true);
        }
    }

    const sf::FloatRect bounds = activeChar.sprite.getLocalBounds();
    if (bounds.size.x > 0.f && bounds.size.y > 0.f) {
        activeChar.sprite.setOrigin({bounds.size.x / 2.f, bounds.size.y / 2.f});
    }

    // ================================================================
    //  POSITION : slot + customX/Y (même si pos != Custom)
    //  Cela permet d'ajuster les positions Left/Right/Center
    // ================================================================
    sf::Vector2f basePos = slotPos(cmd.pos);
    // Ajout de customX/Y quel que soit le cas
    basePos.x += cmd.customX;
    basePos.y += cmd.customY;

    activeChar.position = basePos;
    activeChar.sprite.setPosition(basePos);

    float scale = def.scale;
    activeChar.sprite.setScale({cmd.flip ? -scale : scale, scale});

    activeChar.currentColor = sf::Color::White;

    if (cmd.show) {
        float fadeDur = (cmd.fadeDuration > 0.f) ? cmd.fadeDuration : def.fadeDuration;
        if (fadeDur > 0.f) {
            activeChar.currentAlpha = 0.f;
            activeChar.targetAlpha = 255.f;
            activeChar.isFading = true;
            activeChar.fadeDuration = fadeDur;
            activeChar.fadeElapsed = 0.f;
            activeChar.sprite.setColor(sf::Color(activeChar.currentColor.r, activeChar.currentColor.g, activeChar.currentColor.b, 0));
        } else {
            activeChar.currentAlpha = 255.f;
            activeChar.targetAlpha = 255.f;
            activeChar.isFading = false;
            activeChar.sprite.setColor(sf::Color(activeChar.currentColor.r, activeChar.currentColor.g, activeChar.currentColor.b, 255));
        }
    } else {
        activeChar.targetAlpha = 255.f;
        if (!activeChar.isFading) {
            activeChar.sprite.setColor(sf::Color(activeChar.currentColor.r, activeChar.currentColor.g, activeChar.currentColor.b, static_cast<std::uint8_t>(activeChar.currentAlpha)));
        }
    }
}

// ================================================================
//  CONTRÔLE AVANCÉ DES PERSONNAGES
// ================================================================
void LightNovelSystem::setCharacterFadeDuration(const std::string& id, float duration) {
    auto it = m_charDefs.find(id);
    if (it != m_charDefs.end()) {
        it->second.fadeDuration = duration;
    }
}

void LightNovelSystem::setCharacterExpression(const std::string& id, const std::string& expression, float fadeDuration) {
    auto defIt = m_charDefs.find(id);
    if (defIt == m_charDefs.end()) return;

    std::string texId;
    auto exprIt = defIt->second.expressions.find(expression);
    if (exprIt != defIt->second.expressions.end()) {
        texId = exprIt->second;
    } else {
        return;
    }

    auto charIt = m_chars.find(id);
    if (charIt == m_chars.end()) return;

    auto& activeChar = charIt->second;

    if (m_res && m_res->hasTexture(texId)) {
        sf::Texture& tex = m_res->getTexture(texId);
        activeChar.sprite.setTexture(tex, true);
        activeChar.sprite.setPosition(activeChar.position);

        const sf::FloatRect bounds = activeChar.sprite.getLocalBounds();
        activeChar.sprite.setOrigin({bounds.size.x / 2.f, bounds.size.y / 2.f});

        float scale = defIt->second.scale;
        activeChar.sprite.setScale({activeChar.flip ? -scale : scale, scale});
    }

    float duration = (fadeDuration >= 0.f) ? fadeDuration : defIt->second.fadeDuration;
    if (activeChar.currentAlpha > 0.f && activeChar.targetAlpha > 0.f && fadeDuration < 0.f) {
        // deja visible : on change l'image sans repasser par 0
    } else if (duration > 0.f) {
        activeChar.currentAlpha = 0.f;
        activeChar.targetAlpha = 255.f;
        activeChar.isFading = true;
        activeChar.fadeDuration = duration;
        activeChar.fadeElapsed = 0.f;
        activeChar.sprite.setColor(sf::Color(activeChar.currentColor.r, activeChar.currentColor.g, activeChar.currentColor.b, 0));
    } else {
        activeChar.currentAlpha = 255.f;
        activeChar.targetAlpha = 255.f;
        activeChar.isFading = false;
        activeChar.sprite.setColor(sf::Color(activeChar.currentColor.r, activeChar.currentColor.g, activeChar.currentColor.b, 255));
    }

    activeChar.currentExpression = expression;
}

void LightNovelSystem::setCharacterAlpha(const std::string& id, uint8_t alpha) {
    auto it = m_chars.find(id);
    if (it != m_chars.end()) {
        it->second.currentAlpha = static_cast<float>(alpha);
        it->second.targetAlpha = static_cast<float>(alpha);
        it->second.isFading = false;
        it->second.sprite.setColor(sf::Color(it->second.currentColor.r, it->second.currentColor.g, it->second.currentColor.b, alpha));
    }
}

bool LightNovelSystem::isCharacterFading(const std::string& id) const {
    auto it = m_chars.find(id);
    return (it != m_chars.end()) ? it->second.isFading : false;
}

void LightNovelSystem::setCharacterFadeCallback(const std::string& id, std::function<void()> callback) {
    auto it = m_chars.find(id);
    if (it != m_chars.end()) {
        it->second.fadeCallback = callback;
    }
}

sf::Sprite LightNovelSystem::getCharacterSprite(const std::string& id) const {
    auto it = m_chars.find(id);
    if (it != m_chars.end()) {
        return it->second.sprite;
    }
    return sf::Sprite(getDummyTexture());
}

sf::Sprite& LightNovelSystem::getCharacterSpriteRef(const std::string& id) {
    auto it = m_chars.find(id);
    if (it != m_chars.end()) {
        return it->second.sprite;
    }
    static sf::Sprite dummy(getDummyTexture());
    return dummy;
}

// ================================================================
//  UPDATE FADES
// ================================================================
void LightNovelSystem::updateBgFade(float dt) {
    if (!m_bgFading || !m_bgNextValid) return;

    m_bgFadeT += dt;
    float t = std::min(m_bgFadeT / std::max(m_bgFadeDur, 0.0001f), 1.f);
    m_bgNext.setColor(sf::Color(255, 255, 255, static_cast<std::uint8_t>(t * 255.f)));

    if (t >= 1.f) {
        m_bgCurrent = m_bgNext;
        m_bgCurrent.setColor(sf::Color::White);
        m_bgCurrentValid = true;
        m_bgNextValid = false;
        m_bgFading = false;
    }
}

void LightNovelSystem::updateCharFades(float dt) {
    for (auto it = m_chars.begin(); it != m_chars.end();) {
        auto& c = it->second;

        if (c.isFading) {
            c.fadeElapsed += dt;
            float progress = std::min(c.fadeElapsed / std::max(c.fadeDuration, 0.0001f), 1.f);
            c.currentAlpha = c.fadeFromAlpha + (c.targetAlpha - c.fadeFromAlpha) * progress;
            c.sprite.setColor(sf::Color(c.currentColor.r, c.currentColor.g, c.currentColor.b, static_cast<std::uint8_t>(c.currentAlpha)));

            if (progress >= 1.f) {
                c.isFading = false;
                c.currentAlpha = c.targetAlpha;
                c.sprite.setColor(sf::Color(c.currentColor.r, c.currentColor.g, c.currentColor.b, static_cast<std::uint8_t>(c.currentAlpha)));
                if (c.fadeCallback) {
                    c.fadeCallback();
                    c.fadeCallback = nullptr;
                }
            }
        }

        if (c.targetAlpha == 0.f && c.currentAlpha == 0.f && !c.isFading) {
            it = m_chars.erase(it);
        } else {
            ++it;
        }
    }
}

void LightNovelSystem::flash(const sf::Color& color, float duration) {
    m_flashColor = color;
    m_flashDuration = duration;
    m_flashTimer = duration;
    m_flashRect.setSize(m_cfg.virtualSize);
}

// ================================================================
//  UPDATE
// ================================================================
void LightNovelSystem::update(float dt) {
    updateBgFade(dt);
    updateCharFades(dt);

    if (m_flashTimer > 0.f) {
        m_flashTimer -= dt;
        if (m_flashTimer <= 0.f) m_flashDuration = 0.f;
    }

    m_textEffect.update(dt);

    if (m_state == LNState::Typing) {
        if (m_textEffect.isFinished("main")) enterWaitState();
        else if (m_cfg.skipMode && (m_skipUnread || isLineRead(m_lineIdx))) finishTypewriter();
    }

    if (m_cfg.skipMode && m_state == LNState::WaitInput && (m_skipUnread || isLineRead(m_lineIdx))) {
        m_skipTimer += dt;
        if (m_skipTimer >= 0.05f) { m_skipTimer = 0.f; advance(); }
    } else {
        m_skipTimer = 0.f;
    }

    if (m_state == LNState::WaitAuto || (m_state == LNState::WaitInput && m_autoMode)) {
        m_autoTimer += dt;
        if (m_autoTimer >= m_autoDelay) {
            m_autoTimer = 0.f;
            advance();
        }
    }
}

// ================================================================
//  HANDLE EVENTS
// ================================================================
void LightNovelSystem::handleEvent(const sf::Event& event, const sf::RenderWindow& window) {
    if (m_state == LNState::Finished) return;

    sf::View virtualView = window.getView();
    virtualView.setSize(m_cfg.virtualSize);
    virtualView.setCenter({m_cfg.virtualSize.x / 2.f, m_cfg.virtualSize.y / 2.f});

    if (m_state == LNState::Choice) {
        sf::Vector2i mousePos = m_input ? m_input->getMousePosition() : sf::Mouse::getPosition(window);
        sf::Vector2f virtualMouse = window.mapPixelToCoords(mousePos, virtualView);

        if (virtualMouse.x >= 0 && virtualMouse.x <= m_cfg.virtualSize.x &&
            virtualMouse.y >= 0 && virtualMouse.y <= m_cfg.virtualSize.y) {
            m_hovered = -1;
            const LNLine* line = curLine();
            if (line && line->isChoice) {
                float startY = m_cfg.virtualSize.y * 0.4f;
                float w = m_cfg.choiceW;
                float h = m_cfg.choiceH;
                float x = (m_cfg.virtualSize.x - w) * 0.5f;

                for (size_t i = 0; i < m_visibleChoices.size(); ++i) {
                    float y = startY + i * (h + m_cfg.choiceGap);
                    if (virtualMouse.x >= x && virtualMouse.x <= x + w &&
                        virtualMouse.y >= y && virtualMouse.y <= y + h) {
                        m_hovered = static_cast<int>(i);
                        break;
                    }
                }
            }
        } else {
            m_hovered = -1;
        }

        if (const auto* mousePressed = event.getIf<sf::Event::MouseButtonPressed>()) {
            if (mousePressed->button == sf::Mouse::Button::Left && m_hovered != -1) {
                applyChoice(m_hovered);
                return;
            }
        }

        if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
            if (key->code == sf::Keyboard::Key::Down || key->code == sf::Keyboard::Key::S) { selectNextChoice(); return; }
            if (key->code == sf::Keyboard::Key::Up || key->code == sf::Keyboard::Key::W) { selectPreviousChoice(); return; }
            if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space) { confirmChoice(); return; }
        }
    }

    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::H) { m_uiHidden = !m_uiHidden; return; }
    }
    if (m_uiHidden) {
        if (event.is<sf::Event::MouseButtonPressed>()) m_uiHidden = false;
        return;
    }

    if (m_state == LNState::Typing || m_state == LNState::WaitInput) {
        bool advancePressed = false;

        if (const auto* keyPressed = event.getIf<sf::Event::KeyPressed>()) {
            if (keyPressed->code == sf::Keyboard::Key::Space ||
                keyPressed->code == sf::Keyboard::Key::Enter) {
                advancePressed = true;
            }
        }

        if (const auto* mousePressed = event.getIf<sf::Event::MouseButtonPressed>()) {
            if (mousePressed->button == sf::Mouse::Button::Left) {
                advancePressed = true;
            }
        }

        if (advancePressed) {
            if (m_state == LNState::Typing) {
                finishTypewriter();
            } else if (m_state == LNState::WaitInput) {
                advance();
            }
        }
    }
}

// ================================================================
//  RENDER
// ================================================================
void LightNovelSystem::render(sf::RenderWindow& window) {
    sf::View oldView = window.getView();

    sf::View virtualView = oldView;
    virtualView.setSize(m_cfg.virtualSize);
    virtualView.setCenter({m_cfg.virtualSize.x / 2.f, m_cfg.virtualSize.y / 2.f});
    window.setView(virtualView);

    if (m_bgCurrentValid) window.draw(m_bgCurrent);
    if (m_bgFading && m_bgNextValid) window.draw(m_bgNext);

    {
        std::vector<const LNActiveChar*> ordered;
        for (const auto& [id, ch] : m_chars) ordered.push_back(&ch);
        std::sort(ordered.begin(), ordered.end(), [](const LNActiveChar* a, const LNActiveChar* b) { return a->position.x < b->position.x || (a->position.x == b->position.x && a->id < b->id); });
        for (const auto* ch : ordered) window.draw(ch->sprite);
    }

    if (m_state != LNState::Finished && !m_uiHidden) {
        if (m_boxTextValid) {
            const sf::FloatRect tbBounds = m_boxTextSprite.getLocalBounds();
            m_boxTextSprite.setOrigin({tbBounds.size.x / 2.f, tbBounds.size.y / 2.f});
            m_boxTextSprite.setPosition({
                m_cfg.textBoxPos.x + tbBounds.size.x / 2.f,
                m_cfg.textBoxPos.y + tbBounds.size.y / 2.f
            });
            window.draw(m_boxTextSprite);
        } else {
            sf::RectangleShape fallback(m_cfg.textBoxSize);
            fallback.setPosition(m_cfg.textBoxPos);
            fallback.setFillColor(m_cfg.textBoxColor);
            window.draw(fallback);
        }

        if (m_boxNameValid) {
            const sf::FloatRect nbBounds = m_boxNameSprite.getLocalBounds();
            m_boxNameSprite.setOrigin({nbBounds.size.x / 2.f, nbBounds.size.y / 2.f});
            m_boxNameSprite.setPosition({
                m_cfg.nameBoxPos.x + nbBounds.size.x / 2.f,
                m_cfg.nameBoxPos.y + nbBounds.size.y / 2.f
            });
            window.draw(m_boxNameSprite);
        } else {
            sf::RectangleShape fallback(m_cfg.nameBoxSize);
            fallback.setPosition(m_cfg.nameBoxPos);
            fallback.setFillColor(m_cfg.nameBoxColor);
            window.draw(fallback);
        }

        if (m_state == LNState::Choice) {
            const LNLine* line = curLine();
            if (line && line->isChoice) {
                float startY = m_cfg.virtualSize.y * 0.4f;
                int highlighted = m_hovered >= 0 ? m_hovered : m_selectedChoice;
                for (size_t i = 0; i < m_visibleChoices.size(); ++i) {
                    float w = m_cfg.choiceW;
                    float h = m_cfg.choiceH;
                    float x = (m_cfg.virtualSize.x - w) * 0.5f;
                    float y = startY + i * (h + m_cfg.choiceGap);

                    if (m_choiceSpritesValid) {
                        sf::Sprite& choiceSprite = (static_cast<int>(i) == highlighted)
                                                   ? m_choiceSpriteHover
                                                   : m_choiceSpriteNormal;
                        auto texSize = choiceSprite.getTexture().getSize();
                        if (texSize.x > 0 && texSize.y > 0) {
                            choiceSprite.setOrigin({texSize.x / 2.f, texSize.y / 2.f});
                            choiceSprite.setScale({w / texSize.x, h / texSize.y});
                            choiceSprite.setPosition({x + w / 2.f, y + h / 2.f});
                            window.draw(choiceSprite);
                        }
                    } else {
                        sf::RectangleShape choiceBox({w, h});
                        choiceBox.setPosition({x, y});
                        choiceBox.setFillColor((static_cast<int>(i) == highlighted)
                                               ? m_cfg.choiceHoverColor
                                               : m_cfg.choiceBgColor);
                        choiceBox.setOutlineColor(sf::Color::White);
                        choiceBox.setOutlineThickness(1.f);
                        window.draw(choiceBox);
                    }

                    if (m_res && !m_cfg.fontId.empty()) {
                        sf::Font& font = m_res->getFont(m_cfg.fontId);
                        const std::string label = interpolate(line->choices[m_visibleChoices[i]].text);
                        sf::Text choiceTxt(font, sf::String::fromUtf8(label.begin(), label.end()),
                                           m_cfg.choiceFontSize);
                        choiceTxt.setFillColor(m_cfg.choiceTextColor);
                        sf::FloatRect textBounds = choiceTxt.getLocalBounds();
                        choiceTxt.setPosition({
                            x + (w - textBounds.size.x) * 0.5f - textBounds.position.x,
                            y + (h - textBounds.size.y) * 0.5f - textBounds.position.y
                        });
                        window.draw(choiceTxt);
                    }
                }
            }
        }
    }

    if (m_state != LNState::Finished && !m_uiHidden) {
        m_textEffect.render(window);
    }

    if (m_flashTimer > 0.f && m_flashDuration > 0.f) {
        float factor = m_flashTimer / m_flashDuration;
        sf::Color finalColor = m_flashColor;
        finalColor.a = static_cast<std::uint8_t>(factor * m_flashColor.a);
        m_flashRect.setFillColor(finalColor);
        window.draw(m_flashRect);
    }

    window.setView(oldView);
}

// ================================================================
//  JSON SERIALIZATION (AJOUT DES NOUVEAUX CHAMPS)
// ================================================================

nlohmann::json LNCharDef::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["name"] = name;
    j["nameColor"] = {nameColor.r, nameColor.g, nameColor.b};
    j["scale"] = scale;
    j["fadeDuration"] = fadeDuration;
    j["typingSoundId"] = typingSoundId;
    j["expressions"] = expressions;
    return j;
}

LNCharDef LNCharDef::fromJson(const nlohmann::json& j) {
    LNCharDef d;
    d.id = j.value("id", "");
    d.name = j.value("name", "");
    d.scale = j.value("scale", 1.f);
    d.fadeDuration = j.value("fadeDuration", 0.3f);
    d.typingSoundId = j.value("typingSoundId", "");

    if (j.contains("nameColor") && j["nameColor"].is_array()) {
        auto arr = j["nameColor"];
        if (arr.size() >= 3) {
            d.nameColor = sf::Color(arr[0].get<int>(), arr[1].get<int>(), arr[2].get<int>());
        }
    }

    if (j.contains("expressions") && j["expressions"].is_object()) {
        for (auto& el : j["expressions"].items()) {
            d.expressions[el.key()] = el.value().get<std::string>();
        }
    }
    return d;
}

nlohmann::json LNChoice::toJson() const {
    nlohmann::json j;
    j["text"] = text;
    j["goto"] = gotoLabel;
    j["scene"] = gotoScene;
    if (!condition.empty()) j["condition"] = condition;
    if (!actions.empty()) j["actions"] = actions;
    return j;
}

LNChoice LNChoice::fromJson(const nlohmann::json& j) {
    LNChoice c;
    c.text = j.value("text", "");
    c.gotoLabel = j.value("goto", "");
    c.gotoScene = j.value("scene", "");
    c.condition = j.value("condition", "");
    if (j.contains("actions") && j["actions"].is_array()) for (const auto& a : j["actions"]) if (a.is_string()) c.actions.push_back(a.get<std::string>());
    return c;
}

nlohmann::json LNLine::CharCmd::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["expression"] = expression;
    std::string posStr;
    switch(pos) {
        case LNCharPos::Left: posStr = "left"; break;
        case LNCharPos::CenterLeft: posStr = "centerLeft"; break;
        case LNCharPos::Center: posStr = "center"; break;
        case LNCharPos::CenterRight: posStr = "centerRight"; break;
        case LNCharPos::Right: posStr = "right"; break;
        case LNCharPos::Custom: posStr = "custom"; break;
        default: posStr = "center"; break;
    }
    j["position"] = posStr;
    j["show"] = show;
    j["hide"] = hide;
    j["flip"] = flip;
    j["x"] = customX;
    j["y"] = customY;
    j["fadeDuration"] = fadeDuration;
    return j;
}

LNLine::CharCmd LNLine::CharCmd::fromJson(const nlohmann::json& j) {
    CharCmd cmd;
    cmd.id = j.value("id", "");
    cmd.expression = j.value("expression", "");
    cmd.show = j.value("show", false);
    cmd.hide = j.value("hide", false);
    cmd.flip = j.value("flip", false);
    cmd.customX = j.value("x", 0.f);
    cmd.customY = j.value("y", 0.f);
    cmd.fadeDuration = j.value("fadeDuration", -1.f);

    std::string pos = j.value("position", "center");
    if (pos == "left")          cmd.pos = LNCharPos::Left;
    else if (pos == "centerLeft") cmd.pos = LNCharPos::CenterLeft;
    else if (pos == "centerRight") cmd.pos = LNCharPos::CenterRight;
    else if (pos == "right")    cmd.pos = LNCharPos::Right;
    else if (pos == "custom")   cmd.pos = LNCharPos::Custom;
    else                        cmd.pos = LNCharPos::Center;

    return cmd;
}

nlohmann::json LNLine::toJson() const {
    nlohmann::json j;
    j["speaker"] = speaker;
    j["text"] = text;
    j["textSpeed"] = textSpeed;
    j["background"] = bgTextureId;
    j["bgFadeDur"] = bgFadeDur;
    j["playSound"] = playSoundId;
    j["playMusic"] = playMusicId;
    j["label"] = label;
    j["gotoLabel"] = gotoLabel;
    j["gotoScene"] = gotoScene;
    j["isChoice"] = isChoice;
    j["typingSoundId"] = typingSoundId;
    j["lineWrapWidthOverride"] = lineWrapWidthOverride;
    j["textOffsetX"] = textOffsetX;
    j["textOffsetY"] = textOffsetY;
    j["nameOffsetX"] = nameOffsetX;
    j["nameOffsetY"] = nameOffsetY;
    if (!actionType.empty()) { j["actionType"] = actionType; j["actionParam"] = actionParam; }
    if (!condition.empty()) j["condition"] = condition;
    if (!actions.empty()) j["actions"] = actions;

    for (const auto& cmd : charCmds) j["charCmds"].push_back(cmd.toJson());
    for (const auto& choice : choices) j["choices"].push_back(choice.toJson());

    return j;
}

LNLine LNLine::fromJson(const nlohmann::json& j) {
    LNLine l;
    l.speaker = j.value("speaker", "");
    l.text = j.value("text", "");
    l.textSpeed = j.value("textSpeed", -1.f);
    l.bgTextureId = j.value("background", "");
    l.bgFadeDur = j.value("bgFadeDur", 0.5f);
    l.playSoundId = j.value("playSound", "");
    l.playMusicId = j.value("playMusic", "");
    l.label = j.value("label", "");
    l.gotoLabel = j.value("gotoLabel", "");
    l.gotoScene = j.value("gotoScene", "");
    l.isChoice = j.value("isChoice", false);
    l.typingSoundId = j.value("typingSoundId", "");
    l.lineWrapWidthOverride = j.value("lineWrapWidthOverride", -1.f);
    l.textOffsetX = j.value("textOffsetX", 0.f);
    l.textOffsetY = j.value("textOffsetY", 0.f);
    l.nameOffsetX = j.value("nameOffsetX", 0.f);
    l.nameOffsetY = j.value("nameOffsetY", 0.f);
    l.actionType = j.value("actionType", "");
    l.actionParam = j.value("actionParam", "");
    l.condition = j.value("condition", "");
    if (j.contains("actions") && j["actions"].is_array()) for (const auto& a : j["actions"]) if (a.is_string()) l.actions.push_back(a.get<std::string>());

    if (j.contains("charCmds") && j["charCmds"].is_array()) {
        for (const auto& jc : j["charCmds"]) {
            l.charCmds.push_back(CharCmd::fromJson(jc));
        }
    }

    if (l.isChoice && j.contains("choices") && j["choices"].is_array()) {
        for (const auto& jch : j["choices"]) {
            l.choices.push_back(LNChoice::fromJson(jch));
        }
    }

    return l;
}

nlohmann::json LNScene::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    for (const auto& line : lines) j["lines"].push_back(line.toJson());
    return j;
}

LNScene LNScene::fromJson(const nlohmann::json& j) {
    LNScene s;
    s.id = j.value("id", "");
    if (j.contains("lines") && j["lines"].is_array()) {
        for (const auto& jl : j["lines"]) {
            s.lines.push_back(LNLine::fromJson(jl));
        }
    }
    return s;
}

// ================================================================
//  SAVE / LOAD
// ================================================================
nlohmann::json LightNovelSystem::saveState() const {
    nlohmann::json j;
    j["sceneId"]        = m_sceneId;
    j["lineIdx"]        = m_lineIdx;
    j["state"]          = static_cast<int>(m_state);
    j["flags"]          = m_flags;
    j["vars"]           = m_vars;
    j["strs"]           = m_strs;
    j["backlogSize"]    = m_backlog.size();
    j["history"]        = m_history;
    j["currentBgId"]    = m_currentBgId;
    j["currentMusicId"] = m_currentMusicId;

    nlohmann::json chArr = nlohmann::json::array();
    for (const auto& pair : m_chars) {
        if (pair.second.targetAlpha <= 0.f) continue;
        nlohmann::json ch;
        ch["id"] = pair.second.id;
        ch["expr"] = pair.second.currentExpression;
        ch["slot"] = static_cast<int>(pair.second.slot);
        ch["alpha"] = pair.second.targetAlpha;
        ch["flip"] = pair.second.flip;
        ch["posX"] = pair.second.position.x;
        ch["posY"] = pair.second.position.y;
        chArr.push_back(ch);
    }
    j["activeChars"] = chArr;
    return j;
}

void LightNovelSystem::loadState(const nlohmann::json& j) {
    loadStateInternal(j);
}

bool LightNovelSystem::loadStateInternal(const nlohmann::json& j) {
    struct RestoreGuard { bool& f; explicit RestoreGuard(bool& x) : f(x) { f = true; } ~RestoreGuard() { f = false; } } restoreGuard(m_restoring);
    try {
        m_sceneId = j.value("sceneId", "");
        m_lineIdx = j.value("lineIdx", -1);
        m_state   = static_cast<LNState>(j.value("state", 0));

        if (j.contains("flags")) m_flags = j["flags"].get<std::unordered_map<std::string, bool>>();
        if (j.contains("vars"))  m_vars  = j["vars"].get<std::unordered_map<std::string, int>>();
        if (j.contains("strs"))  m_strs  = j["strs"].get<std::unordered_map<std::string, std::string>>();
        if (j.contains("history")) m_history = j["history"].get<std::vector<std::string>>();
        if (j.contains("backlogSize")) {
            size_t n = j["backlogSize"].get<size_t>();
            if (n < m_backlog.size()) m_backlog.resize(n);
        }

        const std::string bgId = j.value("currentBgId", "");
        if (!bgId.empty()) setBackground(bgId, 0.f);

        const std::string musicId = j.value("currentMusicId", "");
        if (!musicId.empty() && m_audio) {
            m_audio->playMusic(musicId);
            m_currentMusicId = musicId;
        }

        m_chars.clear();
        if (j.contains("activeChars") && j["activeChars"].is_array()) {
            for (const auto& ch : j["activeChars"]) {
                LNLine::CharCmd cmd;
                cmd.id         = ch.value("id",   "");
                cmd.expression = ch.value("expr", "");
                cmd.pos        = static_cast<LNCharPos>(ch.value("slot", 2));
                cmd.flip       = ch.value("flip", false);
                cmd.show = false;
                cmd.hide = false;
                applyCharCmd(cmd);
                auto it = m_chars.find(cmd.id);
                if (it != m_chars.end()) {
                    float a = ch.value("alpha", 255.f);
                    it->second.currentAlpha = a;
                    it->second.targetAlpha = a;
                    it->second.isFading = false;
                    it->second.position.x = ch.value("posX", it->second.position.x);
                    it->second.position.y = ch.value("posY", it->second.position.y);
                    it->second.sprite.setPosition(it->second.position);
                    it->second.sprite.setColor(sf::Color(255, 255, 255, static_cast<std::uint8_t>(a)));
                }
            }
        }

        LNScene* scene = curScene();
        if (scene && m_lineIdx >= 0 && m_lineIdx < static_cast<int>(scene->lines.size())) {
            m_jumpDepth = 0;
            applyLine(scene->lines[m_lineIdx]);
            return true;
        } else {
            m_state = LNState::Finished;
            return false;
        }
    } catch (const std::exception& e) {
        WIN_LOG_ERROR(std::string("LightNovel::loadState: ") + e.what());
        m_state = LNState::Finished;
        return false;
    }
}

// ================================================================
//  ROLLBACK
// ================================================================
void LightNovelSystem::pushRollback() {
    if (m_restoring || !m_hasSnap) return;
    m_rollbackStack.push_back(m_curSnapshot);
    if (static_cast<int>(m_rollbackStack.size()) > MAX_ROLLBACK)
        m_rollbackStack.erase(m_rollbackStack.begin());
}

void LightNovelSystem::rollback() {
    if (m_rollbackStack.empty()) return;
    nlohmann::json state = m_rollbackStack.back();
    m_rollbackStack.pop_back();
    loadState(state);
}

// ================================================================
//  SLOTS
// ================================================================
bool LightNovelSystem::saveSlot(int slot) {
#ifdef _WIN32
    ::CreateDirectoryA("saves", nullptr);
#else
    ::mkdir("saves", 0755);
#endif
    const std::string path = "saves/ln_slot_" + std::to_string(slot) + ".json";
    std::ofstream f(path);
    if (!f.is_open()) { WIN_LOG_ERROR("saveSlot: cannot write " + path); return false; }
    f << saveState().dump(4);
    WIN_LOG_INFO("Slot " + std::to_string(slot) + " saved");
    return true;
}

bool LightNovelSystem::loadSlot(int slot) {
    const std::string path = "saves/ln_slot_" + std::to_string(slot) + ".json";
    std::ifstream f(path);
    if (!f.is_open()) { WIN_LOG_ERROR("loadSlot: cannot open " + path); return false; }
    nlohmann::json state;
    try { f >> state; }
    catch (...) { WIN_LOG_ERROR("loadSlot: JSON parse error"); return false; }
    m_rollbackStack.clear();
    if (!loadStateInternal(state)) return false;
    WIN_LOG_INFO("Slot " + std::to_string(slot) + " loaded");
    return true;
}

bool LightNovelSystem::hasSlot(int slot) const {
    return std::ifstream("saves/ln_slot_" + std::to_string(slot) + ".json").is_open();
}

} // namespace Gameplay
} // namespace win