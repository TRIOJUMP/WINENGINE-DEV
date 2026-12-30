// win/Effects/TextEffect.cpp
#include "win/Effects/TextEffect.hpp"
#include <win/Audio/AudioManager.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <random>

namespace win {
namespace Effects {

static float randFloat01() {
    static thread_local std::mt19937 rng(static_cast<unsigned int>(std::time(nullptr)));
    static thread_local std::uniform_real_distribution<float> dist(0.f, 1.f);
    return dist(rng);
}

static int randIntRange(int minVal, int maxVal) {
    static thread_local std::mt19937 rng(static_cast<unsigned int>(std::time(nullptr)) ^ 0x9e3779b9u);
    std::uniform_int_distribution<int> dist(minVal, maxVal);
    return dist(rng);
}

// =========================================================
// PARSE TAGS
// =========================================================
static std::vector<std::pair<std::string, LocalStyle>> parseTags(const std::string& input, const LocalStyle& baseStyle) {
    std::vector<std::pair<std::string, LocalStyle>> result;
    std::string current;
    std::vector<LocalStyle> styleStack;
    styleStack.push_back(baseStyle);

    size_t pos = 0;
    while (pos < input.size()) {
        if (input[pos] == '<') {
            size_t end = input.find('>', pos);
            if (end != std::string::npos) {
                std::string tag = input.substr(pos + 1, end - pos - 1);
                if (!tag.empty() && tag[0] == '/') {
                    if (styleStack.size() > 1) styleStack.pop_back();
                    pos = end + 1;
                    continue;
                }
                LocalStyle newStyle = styleStack.back();
                if (tag.find("color=") == 0) {
                    std::string colorStr = tag.substr(6);
                    if (colorStr.size() >= 2 && colorStr.front() == '"' && colorStr.back() == '"')
                        colorStr = colorStr.substr(1, colorStr.size() - 2);
                    sf::Color col = sf::Color::White;
                    if (colorStr.size() == 7 && colorStr[0] == '#') {
                        unsigned int r = 255, g = 255, b = 255;
                        if (std::sscanf(colorStr.c_str() + 1, "%02x%02x%02x", &r, &g, &b) == 3) {
                            col = sf::Color(static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b));
                        }
                    }
                    newStyle.color = col;
                    newStyle.hasColor = true;
                    styleStack.push_back(newStyle);
                }
                else if (tag == "wave")       { newStyle.effect = TextEffectType::Wave;       styleStack.push_back(newStyle); }
                else if (tag == "bounce")     { newStyle.effect = TextEffectType::Bounce;     styleStack.push_back(newStyle); }
                else if (tag == "shake")      { newStyle.effect = TextEffectType::Shake;      styleStack.push_back(newStyle); }
                else if (tag == "rainbow")    { newStyle.effect = TextEffectType::Rainbow;    styleStack.push_back(newStyle); }
                else if (tag == "glitch")     { newStyle.effect = TextEffectType::Glitch;     styleStack.push_back(newStyle); }
                else if (tag == "neon")       { newStyle.effect = TextEffectType::Neon;       styleStack.push_back(newStyle); }
                else if (tag == "fadein")     { newStyle.effect = TextEffectType::FadeIn;     styleStack.push_back(newStyle); }
                else if (tag == "fadeout")    { newStyle.effect = TextEffectType::FadeOut;    styleStack.push_back(newStyle); }
                else if (tag == "typewriter") { newStyle.effect = TextEffectType::Typewriter; styleStack.push_back(newStyle); }
                else if (tag == "gradient")   { newStyle.effect = TextEffectType::Gradient;   styleStack.push_back(newStyle); }
                else if (tag == "float")      { newStyle.effect = TextEffectType::Float;      styleStack.push_back(newStyle); }
                else if (tag == "pulse")      { newStyle.effect = TextEffectType::Pulse;      styleStack.push_back(newStyle); }
                else if (tag == "swing")      { newStyle.effect = TextEffectType::Swing;      styleStack.push_back(newStyle); }
                else if (tag == "matrix")     { newStyle.effect = TextEffectType::Matrix;     styleStack.push_back(newStyle); }
                else if (tag == "fire")       { newStyle.effect = TextEffectType::Fire;       styleStack.push_back(newStyle); }
                else if (tag == "ice")        { newStyle.effect = TextEffectType::Ice;        styleStack.push_back(newStyle); }
                else if (tag == "spin")       { newStyle.effect = TextEffectType::Spin;       styleStack.push_back(newStyle); }
                else if (tag == "spiral")     { newStyle.effect = TextEffectType::Spiral;     styleStack.push_back(newStyle); }
                else if (tag == "chromatic")  { newStyle.effect = TextEffectType::Chromatic;  styleStack.push_back(newStyle); }
                pos = end + 1;
                continue;
            }
        }
        current += input[pos];
        pos++;
        if (pos < input.size() && input[pos] == '<') {
            if (!current.empty()) {
                result.emplace_back(current, styleStack.back());
                current.clear();
            }
        }
    }
    if (!current.empty()) result.emplace_back(current, styleStack.back());
    return result;
}

// =========================================================
// CONSTRUCTEURS / DÉPLACEMENT
// =========================================================
TextEmitter::TextEmitter(TextEmitter&& other) noexcept
    : name(std::move(other.name)), rawContent(std::move(other.rawContent)), plainContent(std::move(other.plainContent)),
      font(other.font), charSize(other.charSize), defaultColor(other.defaultColor), position(other.position), origin(other.origin),
      letterSpacing(other.letterSpacing), lineSpacing(other.lineSpacing), outlineColor(other.outlineColor), outlineThickness(other.outlineThickness),
      dropShadowOffset(std::move(other.dropShadowOffset)), dropShadowColor(other.dropShadowColor), type(other.type),
      active(other.active), loop(other.loop), speed(other.speed), time(other.time), typeTimer(other.typeTimer), typeIndex(other.typeIndex),
      typeDelay(other.typeDelay), finished(other.finished), onComplete(std::move(other.onComplete)), letters(std::move(other.letters)),
      customUpdate(std::move(other.customUpdate)), popUp(other.popUp), popUpDuration(other.popUpDuration), popUpScaleStart(other.popUpScaleStart),
      popUpScaleEnd(other.popUpScaleEnd), glitch(other.glitch), glitchIntensity(other.glitchIntensity), glitchTimer(other.glitchTimer),
      neon(other.neon), neonColor(other.neonColor), neonPulseSpeed(other.neonPulseSpeed), gradient(other.gradient), gradientStart(other.gradientStart),
      gradientEnd(other.gradientEnd), gradientHorizontal(other.gradientHorizontal), showTypeCursor(other.showTypeCursor),
      typeCursorChar(other.typeCursorChar), audioManager(other.audioManager),
      typeSoundName(std::move(other.typeSoundName)), playTypeSound(other.playTypeSound), lineWrapWidth(other.lineWrapWidth), autoNewLine(other.autoNewLine) {}

TextEmitter& TextEmitter::operator=(TextEmitter&& other) noexcept {
    if (this != &other) {
        name = std::move(other.name); rawContent = std::move(other.rawContent); plainContent = std::move(other.plainContent);
        font = other.font; charSize = other.charSize; defaultColor = other.defaultColor; position = other.position; origin = other.origin;
        letterSpacing = other.letterSpacing; lineSpacing = other.lineSpacing; outlineColor = other.outlineColor; outlineThickness = other.outlineThickness;
        dropShadowOffset = std::move(other.dropShadowOffset); dropShadowColor = other.dropShadowColor; type = other.type; active = other.active;
        loop = other.loop; speed = other.speed; time = other.time; typeTimer = other.typeTimer; typeIndex = other.typeIndex; typeDelay = other.typeDelay;
        finished = other.finished; onComplete = std::move(other.onComplete); letters = std::move(other.letters); customUpdate = std::move(other.customUpdate);
        popUp = other.popUp; popUpDuration = other.popUpDuration; popUpScaleStart = other.popUpScaleStart; popUpScaleEnd = other.popUpScaleEnd;
        glitch = other.glitch; glitchIntensity = other.glitchIntensity; glitchTimer = other.glitchTimer; neon = other.neon; neonColor = other.neonColor;
        neonPulseSpeed = other.neonPulseSpeed; gradient = other.gradient; gradientStart = other.gradientStart; gradientEnd = other.gradientEnd;
        gradientHorizontal = other.gradientHorizontal; showTypeCursor = other.showTypeCursor; typeCursorChar = other.typeCursorChar;
        audioManager = other.audioManager; typeSoundName = std::move(other.typeSoundName);
        playTypeSound = other.playTypeSound; lineWrapWidth = other.lineWrapWidth; autoNewLine = other.autoNewLine;
    }
    return *this;
}

TextEffect::TextEffect() { std::srand(static_cast<unsigned>(std::time(nullptr))); }
TextEffect::~TextEffect() {}

// =========================================================
// PARSE ET CONSTRUCTION DES LETTRES (UTF-8 COMPLET)
// =========================================================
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

static size_t utf8CharLen(unsigned char c) {
    if ((c & 0x80u) == 0)    return 1;
    if ((c & 0xE0u) == 0xC0u) return 2;
    if ((c & 0xF0u) == 0xE0u) return 3;
    if ((c & 0xF8u) == 0xF0u) return 4;
    return 1;
}

void TextEffect::parseAndBuildLetters(TextEmitter& e) {
    e.letters.clear();
    if (!e.font) return;

    e.rawContent = convertEscapeSequences(e.rawContent);
    std::string workContent = e.rawContent;

    if (e.autoNewLine && e.lineWrapWidth > 0) {
        auto wrappedLines = wrapText(workContent, *e.font, e.charSize, e.lineWrapWidth);
        std::string joined;
        for (size_t li = 0; li < wrappedLines.size(); ++li) {
            joined += wrappedLines[li];
            if (li + 1 < wrappedLines.size()) joined += '\n';
        }
        workContent = joined;
    }

    e.plainContent.clear();
    bool inTag = false;
    for (char c : workContent) {
        if (c == '<') inTag = true;
        else if (c == '>') inTag = false;
        else if (!inTag) e.plainContent += c;
    }

    LocalStyle defaultStyle;
    defaultStyle.color  = e.defaultColor;
    defaultStyle.effect = e.type;

    auto segments = parseTags(workContent, defaultStyle);

    float x = e.position.x - e.origin.x;
    float y = e.position.y - e.origin.y + 5.f;

    const bool isGlobalTypewriter = (e.type == TextEffectType::Typewriter || e.type == TextEffectType::Matrix);

    for (auto& seg : segments) {
        const std::string& str = seg.first;
        LocalStyle style = seg.second;

        sf::String u32str = sf::String::fromUtf8(str.begin(), str.end());

        for (std::size_t idx = 0; idx < u32str.getSize(); ++idx) {
            char32_t cp = u32str[idx];

            if (cp == U'\n') {
                x = e.position.x - e.origin.x;
                y += e.font->getLineSpacing(e.charSize) + e.lineSpacing;
                TextLetter letter;
                letter.text = sf::Text(*e.font, sf::String(""), e.charSize);
                letter.shadow = sf::Text(*e.font, sf::String(""), e.charSize);
                letter.basePosition = {x, y};
                letter.alpha = 255.f;
                letter.visible = false;
                letter.style = style;
                e.letters.push_back(std::move(letter));
                continue;
            }

            if (cp == U'\t') {
                const auto& spaceGlyph = e.font->getGlyph(U' ', e.charSize, false);
                x += (spaceGlyph.advance + e.letterSpacing) * 4.f;
                TextLetter letter;
                letter.text = sf::Text(*e.font, sf::String(""), e.charSize);
                letter.shadow = sf::Text(*e.font, sf::String(""), e.charSize);
                letter.basePosition = {x, y};
                letter.alpha = 255.f;
                letter.visible = false;
                letter.style = style;
                e.letters.push_back(std::move(letter));
                continue;
            }

            sf::String glyphStr(cp);

            TextLetter letter;
            letter.text = sf::Text(*e.font, glyphStr, e.charSize);

            // Centre d'origine du glyphe pour que PopUp / Pulse / Swing pivotent autour du centre de la lettre
            sf::FloatRect lb = letter.text.getLocalBounds();
            sf::Vector2f centerOff = {lb.position.x + lb.size.x * 0.5f, lb.position.y + lb.size.y * 0.5f};
            letter.glyphCenterOffset = centerOff;
            letter.text.setOrigin(centerOff);

            sf::Vector2f centeredPos = {x + centerOff.x, y + centerOff.y};
            letter.text.setPosition(centeredPos);
            letter.basePosition = centeredPos;
            letter.baseColor = style.hasColor ? style.color : e.defaultColor;

            TextEffectType currentEffect = (style.effect != TextEffectType::None) ? style.effect : e.type;

            if (isGlobalTypewriter || currentEffect == TextEffectType::Typewriter || currentEffect == TextEffectType::Matrix) {
                letter.alpha = 255.f;
                letter.visible = false;
            } else if (currentEffect == TextEffectType::FadeIn) {
                letter.alpha = 0.f;
                letter.visible = true;
            } else {
                letter.alpha = 255.f;
                letter.visible = true;
            }

            letter.style = style;

            sf::Color finalColor = letter.baseColor;
            finalColor.a = static_cast<uint8_t>(std::clamp(letter.alpha, 0.f, 255.f));
            letter.text.setFillColor(finalColor);

            letter.shadow = sf::Text(*e.font, glyphStr, e.charSize);
            letter.shadow.setOrigin(centerOff);
            letter.shadow.setPosition(centeredPos);

            if (e.outlineThickness > 0.f) {
                letter.shadow.setFillColor(e.outlineColor);
                letter.shadow.setOutlineThickness(e.outlineThickness);
                letter.shadow.setOutlineColor(e.outlineColor);
            }
            if (e.dropShadowOffset.x != 0.f || e.dropShadowOffset.y != 0.f) {
                letter.shadow.setFillColor(e.dropShadowColor);
                letter.shadow.setPosition({centeredPos.x + e.dropShadowOffset.x, centeredPos.y + e.dropShadowOffset.y});
            }

            if (e.popUp) {
                letter.scale = e.popUpScaleStart;
                letter.text.setScale({letter.scale, letter.scale});
                letter.shadow.setScale({letter.scale, letter.scale});
            }

            const auto& glyph = e.font->getGlyph(static_cast<std::uint32_t>(cp), e.charSize, false);
            letter.advance = glyph.advance + e.letterSpacing;
            x += letter.advance;

            e.letters.push_back(std::move(letter));
        }
    }
}

// =========================================================
// WRAP TEXT (UTF-8 SAFE)
// =========================================================
std::vector<std::string> TextEffect::wrapText(const std::string& text, sf::Font& font, unsigned int charSize, int maxWidth) {
    std::vector<std::string> lines;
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

    for (size_t i = 0; i < text.size(); ) {
        unsigned char uc = static_cast<unsigned char>(text[i]);
        if (uc == '\n') {
            if (!word.empty()) { currentLine += word; word.clear(); }
            lines.push_back(currentLine);
            currentLine.clear();
            ++i;
        } else if (uc == ' ' || uc == '\t') {
            if (!word.empty()) { currentLine += word; word.clear(); }
            currentLine += text[i];
            ++i;
        } else if (uc == '<') {
            std::string tag;
            while (i < text.size() && text[i] != '>') {
                tag += text[i];
                ++i;
            }
            if (i < text.size() && text[i] == '>') {
                tag += '>';
                ++i;
            }
            word += tag;
        } else {
            size_t len = std::min(utf8CharLen(uc), text.size() - i);
            word.append(text, i, len);
            i += len;

            // Mesure rapide par glyphes (évite de reconstruire sf::Text à chaque caractère)
            if (!currentLine.empty()) {
                float w = 0.f;
                std::string cleanCandidate = stripTags(currentLine + word);
                sf::String u32 = sf::String::fromUtf8(cleanCandidate.begin(), cleanCandidate.end());
                for (std::size_t k = 0; k < u32.getSize(); ++k) {
                    char32_t cp = u32[k];
                    if (cp == U'\t') {
                        w += font.getGlyph(U' ', charSize, false).advance * 4.f;
                    } else {
                        w += font.getGlyph(static_cast<std::uint32_t>(cp), charSize, false).advance;
                    }
                }
                if (w > static_cast<float>(maxWidth)) {
                    lines.push_back(currentLine);
                    currentLine.clear();
                }
            }
        }
    }
    if (!word.empty()) currentLine += word;
    if (!currentLine.empty()) lines.push_back(currentLine);
    return lines;
}

// =========================================================
// SETTERS PUBLICS
// =========================================================
void TextEffect::addText(const std::string& name, const std::string& content, sf::Font& font,
                         unsigned int charSize, const sf::Color& color, const sf::Vector2f& pos,
                         TextEffectType type, bool autoWrap, int wrapWidth) {
    TextEmitter e;
    e.name = name;
    e.rawContent = content;
    e.font = &font;
    e.charSize = charSize;
    e.defaultColor = color;
    e.position = pos;
    e.type = type;
    e.autoNewLine = autoWrap;
    e.lineWrapWidth = autoWrap ? wrapWidth : 0;
    parseAndBuildLetters(e);
    m_emitters[name] = std::move(e);
}

void TextEffect::removeText(const std::string& name) { m_emitters.erase(name); }
TextEmitter& TextEffect::getText(const std::string& name) { return m_emitters.at(name); }
void TextEffect::clear() { m_emitters.clear(); }

void TextEffect::setType(const std::string& name, TextEffectType type) {
    auto it = m_emitters.find(name);
    if (it != m_emitters.end()) {
        it->second.type = type;
        it->second.finished = false;
        it->second.time = 0.f;
        it->second.typeTimer = 0.f;
        it->second.typeIndex = 0;
        parseAndBuildLetters(it->second);
    }
}

void TextEffect::setContent(const std::string& name, const std::string& content) {
    auto it = m_emitters.find(name);
    if (it != m_emitters.end()) {
        it->second.rawContent = content;
        it->second.finished = false;
        it->second.time = 0.f;
        it->second.typeTimer = 0.f;
        it->second.typeIndex = 0;
        parseAndBuildLetters(it->second);
    }
}

void TextEffect::setPosition(const std::string& name, const sf::Vector2f& pos) {
    auto it = m_emitters.find(name);
    if (it == m_emitters.end()) return;
    TextEmitter& e = it->second;
    sf::Vector2f delta = pos - e.position;
    e.position = pos;
    for (auto& l : e.letters) {
        l.basePosition += delta;
        l.text.setPosition(l.text.getPosition() + delta);
        l.shadow.setPosition(l.shadow.getPosition() + delta);
    }
}

void TextEffect::setOrigin(const std::string& name, const sf::Vector2f& origin) {
    auto it = m_emitters.find(name);
    if (it == m_emitters.end()) return;
    TextEmitter& e = it->second;
    sf::Vector2f delta = e.origin - origin;
    e.origin = origin;
    for (auto& l : e.letters) {
        l.basePosition += delta;
        l.text.setPosition(l.text.getPosition() + delta);
        l.shadow.setPosition(l.shadow.getPosition() + delta);
    }
}

void TextEffect::centerOrigin(const std::string& name) {
    auto it = m_emitters.find(name);
    if (it == m_emitters.end()) return;
    TextEmitter& e = it->second;
    if (!e.font || e.plainContent.empty()) return;

    float width = 0.f;
    float maxWidth = 0.f;
    int lines = 1;

    sf::String u32 = sf::String::fromUtf8(e.plainContent.begin(), e.plainContent.end());
    for (std::size_t idx = 0; idx < u32.getSize(); ++idx) {
        char32_t cp = u32[idx];
        if (cp == U'\n') {
            if (width > maxWidth) maxWidth = width;
            width = 0.f;
            lines++;
            continue;
        }
        if (cp == U'\t') {
            const auto& glyph = e.font->getGlyph(U' ', e.charSize, false);
            width += (glyph.advance + e.letterSpacing) * 4.f;
            continue;
        }
        const auto& glyph = e.font->getGlyph(static_cast<std::uint32_t>(cp), e.charSize, false);
        width += glyph.advance + e.letterSpacing;
    }
    if (width > maxWidth) maxWidth = width;

    float height = (e.font->getLineSpacing(e.charSize) + e.lineSpacing) * lines;
    setOrigin(name, {maxWidth * 0.5f, height * 0.5f});
}

void TextEffect::setColor(const std::string& name, const sf::Color& color) {
    auto it = m_emitters.find(name);
    if (it == m_emitters.end()) return;
    it->second.defaultColor = color;
    for (auto& l : it->second.letters) {
        if (!l.style.hasColor) l.baseColor = color;
        sf::Color c = l.baseColor;
        c.a = static_cast<uint8_t>(std::clamp(l.alpha, 0.f, 255.f));
        l.text.setFillColor(c);
    }
}

void TextEffect::setSpeed(const std::string& name, float speed) {
    if (m_emitters.count(name)) m_emitters[name].speed = speed;
}
void TextEffect::setLoop(const std::string& name, bool loop) {
    if (m_emitters.count(name)) m_emitters[name].loop = loop;
}
void TextEffect::setActive(const std::string& name, bool active) {
    if (m_emitters.count(name)) m_emitters[name].active = active;
}
void TextEffect::setTypeDelay(const std::string& name, float delay) {
    if (m_emitters.count(name)) m_emitters[name].typeDelay = std::max(0.001f, delay);
}
void TextEffect::setTypeCursor(const std::string& name, bool enable, char cursorChar) {
    if (m_emitters.count(name)) {
        m_emitters[name].showTypeCursor = enable;
        m_emitters[name].typeCursorChar = cursorChar;
    }
}
void TextEffect::setOnComplete(const std::string& name, std::function<void()> cb) {
    if (m_emitters.count(name)) m_emitters[name].onComplete = std::move(cb);
}

void TextEffect::restart(const std::string& name) {
    auto it = m_emitters.find(name);
    if (it == m_emitters.end()) return;
    TextEmitter& e = it->second;
    e.time = 0.f;
    e.typeTimer = 0.f;
    e.typeIndex = 0;
    e.finished = false;
    const bool isGlobalTypewriter = (e.type == TextEffectType::Typewriter || e.type == TextEffectType::Matrix);
    for (auto& letter : e.letters) {
        TextEffectType currentEffect = (letter.style.effect != TextEffectType::None) ? letter.style.effect : e.type;
        if (isGlobalTypewriter || currentEffect == TextEffectType::Typewriter || currentEffect == TextEffectType::Matrix) {
            letter.visible = false;
            letter.alpha = 255.f;
        } else if (currentEffect == TextEffectType::FadeIn) {
            letter.visible = true;
            letter.alpha = 0.f;
        } else {
            letter.visible = true;
            letter.alpha = 255.f;
        }
        letter.localTime = 0.f;
        letter.rotation = 0.f;
        letter.text.setRotation(sf::degrees(0.f));
        letter.shadow.setRotation(sf::degrees(0.f));
        sf::Color c = letter.baseColor;
        c.a = static_cast<uint8_t>(std::clamp(letter.alpha, 0.f, 255.f));
        letter.text.setFillColor(c);
        if (e.popUp) {
            letter.scale = e.popUpScaleStart;
            letter.text.setScale({letter.scale, letter.scale});
            letter.shadow.setScale({letter.scale, letter.scale});
        } else {
            letter.scale = 1.f;
            letter.text.setScale({1.f, 1.f});
            letter.shadow.setScale({1.f, 1.f});
        }
    }
}

bool TextEffect::isFinished(const std::string& name) const {
    auto it = m_emitters.find(name);
    return it == m_emitters.end() ? true : it->second.finished;
}
void TextEffect::setCustomUpdate(const std::string& name, std::function<void(TextLetter&, int, float)> updateFunc) {
    if (m_emitters.count(name)) m_emitters[name].customUpdate = std::move(updateFunc);
}
void TextEffect::setLineWrap(const std::string& name, int width, bool autoNewLine) {
    if (m_emitters.count(name)) {
        m_emitters[name].lineWrapWidth = width;
        m_emitters[name].autoNewLine = autoNewLine;
        parseAndBuildLetters(m_emitters[name]);
    }
}
void TextEffect::setLetterSpacing(const std::string& name, float spacing) {
    if (!m_emitters.count(name)) return;
    m_emitters[name].letterSpacing = spacing;
    parseAndBuildLetters(m_emitters[name]);
}
void TextEffect::setLineSpacing(const std::string& name, float spacing) {
    if (!m_emitters.count(name)) return;
    m_emitters[name].lineSpacing = spacing;
    parseAndBuildLetters(m_emitters[name]);
}
void TextEffect::setOutline(const std::string& name, const sf::Color& color, float thickness) {
    if (!m_emitters.count(name)) return;
    m_emitters[name].outlineColor = color;
    m_emitters[name].outlineThickness = thickness;
    parseAndBuildLetters(m_emitters[name]);
}
void TextEffect::setDropShadow(const std::string& name, const sf::Vector2f& offset, const sf::Color& color) {
    if (!m_emitters.count(name)) return;
    m_emitters[name].dropShadowOffset = offset;
    m_emitters[name].dropShadowColor = color;
    parseAndBuildLetters(m_emitters[name]);
}
void TextEffect::setPopUp(const std::string& name, bool enable, float duration, float startScale) {
    if (!m_emitters.count(name)) return;
    m_emitters[name].popUp = enable;
    m_emitters[name].popUpDuration = std::max(0.01f, duration);
    m_emitters[name].popUpScaleStart = startScale;
    m_emitters[name].popUpScaleEnd = 1.f;
    for (auto& letter : m_emitters[name].letters) {
        letter.scale = enable ? startScale : 1.f;
        letter.text.setScale({letter.scale, letter.scale});
        letter.shadow.setScale({letter.scale, letter.scale});
    }
}
void TextEffect::setTypeSound(const std::string& name, win::AudioManager& audioManager, const std::string& soundName) {
    if (!m_emitters.count(name)) return;
    auto& e = m_emitters[name];
    e.audioManager = &audioManager;
    e.typeSoundName = soundName;
    e.playTypeSound = true;
}
void TextEffect::setGlitch(const std::string& name, bool enable, float intensity) {
    if (m_emitters.count(name)) {
        m_emitters[name].glitch = enable;
        m_emitters[name].glitchIntensity = intensity;
        if (enable && m_emitters[name].type == TextEffectType::None)
            m_emitters[name].type = TextEffectType::Glitch;
    }
}
void TextEffect::setNeon(const std::string& name, bool enable, const sf::Color& color, float pulseSpeed) {
    if (m_emitters.count(name)) {
        m_emitters[name].neon = enable;
        m_emitters[name].neonColor = color;
        m_emitters[name].neonPulseSpeed = pulseSpeed;
        if (enable && m_emitters[name].type == TextEffectType::None)
            m_emitters[name].type = TextEffectType::Neon;
    }
}
void TextEffect::setGradient(const std::string& name, bool enable, const sf::Color& start, const sf::Color& end, bool horizontal) {
    if (m_emitters.count(name)) {
        m_emitters[name].gradient = enable;
        m_emitters[name].gradientStart = start;
        m_emitters[name].gradientEnd = end;
        m_emitters[name].gradientHorizontal = horizontal;
        if (enable && m_emitters[name].type == TextEffectType::None)
            m_emitters[name].type = TextEffectType::Gradient;
    }
}

// =========================================================
// UPDATES D'APPARITION
// =========================================================
void TextEffect::updateTypewriter(TextEmitter& e, float dt) {
    if (e.finished) return;
    e.typeTimer += dt * e.speed;

    bool revealedAny = false;
    int safetyCounter = 0;
    const int maxLettersPerFrame = 40;

    while (e.typeTimer >= e.typeDelay && e.typeIndex < static_cast<int>(e.letters.size())) {
        auto& l = e.letters[e.typeIndex];
        l.visible = true;
        l.alpha = 255.f;
        l.localTime = 0.f;

        if (e.popUp) {
            l.scale = e.popUpScaleStart;
            l.text.setScale({l.scale, l.scale});
            l.shadow.setScale({l.scale, l.scale});
        }

        if (!l.text.getString().isEmpty()) {
            revealedAny = true;
        }

        e.typeIndex++;
        e.typeTimer -= e.typeDelay;

        if (++safetyCounter >= maxLettersPerFrame) {
            e.typeTimer = 0.f;
            break;
        }
    }

    if (revealedAny && e.playTypeSound && e.audioManager && !e.typeSoundName.empty()) {
        e.audioManager->playSFX(e.typeSoundName);
    }

    if (e.typeIndex >= static_cast<int>(e.letters.size())) {
        e.finished = true;
        if (e.onComplete) e.onComplete();
        if (e.loop) restart(e.name);
    }
}

void TextEffect::updateFadeIn(TextEmitter& e, float dt) {
    if (e.finished) return;
    e.time += dt * e.speed;
    bool allDone = true;
    for (auto& l : e.letters) {
        if (l.style.effect == TextEffectType::FadeIn || e.type == TextEffectType::FadeIn) {
            l.alpha = std::min(l.alpha + dt * 150.f * e.speed, 255.f);
            sf::Color c = l.baseColor;
            c.a = static_cast<uint8_t>(l.alpha);
            l.text.setFillColor(c);
            if (l.alpha < 255.f) allDone = false;
        }
    }
    if (allDone && e.type == TextEffectType::FadeIn) {
        e.finished = true;
        if (e.onComplete) e.onComplete();
        if (e.loop) {
            for (auto& l : e.letters) l.alpha = 0.f;
            e.finished = false;
        }
    }
}

void TextEffect::updateFadeOut(TextEmitter& e, float dt) {
    if (e.finished) return;
    e.time += dt * e.speed;
    bool allDone = true;
    for (auto& l : e.letters) {
        if (l.style.effect == TextEffectType::FadeOut || e.type == TextEffectType::FadeOut) {
            l.alpha = std::max(l.alpha - dt * 150.f * e.speed, 0.f);
            sf::Color c = l.baseColor;
            c.a = static_cast<uint8_t>(l.alpha);
            l.text.setFillColor(c);
            if (l.alpha > 0.f) allDone = false;
        }
    }
    if (allDone && e.type == TextEffectType::FadeOut) {
        e.finished = true;
        if (e.onComplete) e.onComplete();
        if (e.loop) {
            for (auto& l : e.letters) l.alpha = 255.f;
            e.finished = false;
        }
    }
}

void TextEffect::updatePopup(TextEmitter& e, float dt) {
    if (!e.popUp) return;
    const float dur = std::max(0.001f, e.popUpDuration);
    const float step = (dt / dur) * (e.popUpScaleStart - e.popUpScaleEnd);
    for (auto& letter : e.letters) {
        if (!letter.visible) continue;
        if (letter.scale > e.popUpScaleEnd) {
            letter.scale = std::max(e.popUpScaleEnd, letter.scale - step);
            letter.text.setScale({letter.scale, letter.scale});
            letter.shadow.setScale({letter.scale, letter.scale});
        }
    }
}

// =========================================================
// UPDATE PRINCIPAL
// =========================================================
void TextEffect::update(float dt) {
    m_globalTime += dt;
    for (auto& pair : m_emitters) {
        TextEmitter& e = pair.second;
        if (!e.active) continue;

        if (e.type == TextEffectType::Typewriter || e.type == TextEffectType::Matrix) {
            updateTypewriter(e, dt);
        } else if (e.type == TextEffectType::FadeIn) {
            updateFadeIn(e, dt);
        } else if (e.type == TextEffectType::FadeOut) {
            updateFadeOut(e, dt);
        } else if (e.type == TextEffectType::Custom && e.customUpdate) {
            e.time += dt * e.speed;
            for (size_t i = 0; i < e.letters.size(); i++) {
                e.customUpdate(e.letters[i], static_cast<int>(i), e.time);
            }
        } else {
            e.time += dt * e.speed;
        }

        if (e.popUp) {
            updatePopup(e, dt);
        }

        const float denom = static_cast<float>(std::max<size_t>(1, e.letters.size() > 1 ? e.letters.size() - 1 : 1));

        for (size_t i = 0; i < e.letters.size(); i++) {
            auto& l = e.letters[i];
            if (!l.visible || l.text.getString().isEmpty()) continue;

            l.localTime += dt * e.speed;

            TextEffectType eff = (l.style.effect != TextEffectType::None) ? l.style.effect : e.type;
            if ((e.type == TextEffectType::Typewriter || e.type == TextEffectType::Matrix) &&
                l.style.effect == TextEffectType::Typewriter) {
                eff = TextEffectType::None;
            }

            sf::Vector2f finalPos = l.basePosition;
            sf::Color baseC = l.baseColor;
            uint8_t alphaByte = static_cast<uint8_t>(std::clamp(l.alpha, 0.f, 255.f));
            baseC.a = alphaByte;

            switch (eff) {
                case TextEffectType::Wave: {
                    float wave = std::sin(l.localTime * 5.f + static_cast<float>(i) * 0.5f) * 8.f;
                    finalPos.y += wave;
                    l.text.setFillColor(baseC);
                    break;
                }
                case TextEffectType::Bounce: {
                    float bounce = std::fabs(std::sin(l.localTime * 6.f + static_cast<float>(i) * 0.3f)) * -15.f;
                    finalPos.y += bounce;
                    l.text.setFillColor(baseC);
                    break;
                }
                case TextEffectType::Shake: {
                    float ox = (randFloat01() * 2.f - 1.f) * 3.f;
                    float oy = (randFloat01() * 2.f - 1.f) * 3.f;
                    finalPos.x += ox;
                    finalPos.y += oy;
                    l.text.setFillColor(baseC);
                    break;
                }
                case TextEffectType::Rainbow: {
                    float hue = std::fmod(l.localTime * 60.f + static_cast<float>(i) * 20.f, 360.f);
                    sf::Color c = hsvToRgb(hue, 1.f, 1.f);
                    c.a = alphaByte;
                    l.text.setFillColor(c);
                    break;
                }
                case TextEffectType::Glitch: {
                    if (randFloat01() < e.glitchIntensity) {
                        float offsetX = (randFloat01() - 0.5f) * 14.f;
                        float offsetY = (randFloat01() - 0.5f) * 8.f;
                        finalPos.x += offsetX;
                        finalPos.y += offsetY;
                        l.text.setFillColor((randIntRange(0, 1) == 0)
                            ? sf::Color(255, 0, 255, alphaByte)
                            : sf::Color(0, 255, 255, alphaByte));
                    } else {
                        l.text.setFillColor(baseC);
                    }
                    break;
                }
                case TextEffectType::Neon: {
                    float pulse = 0.5f + 0.5f * std::sin(l.localTime * e.neonPulseSpeed);
                    sf::Color neonC = e.neonColor;
                    neonC.a = static_cast<uint8_t>(std::clamp(l.alpha * (0.55f + pulse * 0.45f), 0.f, 255.f));
                    l.text.setFillColor(neonC);
                    l.shadow.setFillColor(sf::Color(neonC.r, neonC.g, neonC.b, static_cast<uint8_t>(80.f * (0.5f + pulse * 0.5f))));
                    l.shadow.setOutlineColor(sf::Color(neonC.r, neonC.g, neonC.b, 45));
                    l.shadow.setOutlineThickness(2.5f);
                    break;
                }
                case TextEffectType::Gradient: {
                    float t = e.gradientHorizontal
                        ? (static_cast<float>(i) / denom)
                        : (static_cast<float>(i % 10) / 9.f);
                    sf::Color gradC = lerpColor(e.gradientStart, e.gradientEnd, std::clamp(t, 0.f, 1.f));
                    gradC.a = alphaByte;
                    l.text.setFillColor(gradC);
                    break;
                }
                case TextEffectType::Float: {
                    float fy = std::sin(l.localTime * 2.4f + static_cast<float>(i) * 0.35f) * 6.f;
                    float rot = std::cos(l.localTime * 1.8f + static_cast<float>(i) * 0.25f) * 6.f;
                    finalPos.y += fy;
                    l.text.setRotation(sf::degrees(rot));
                    l.shadow.setRotation(sf::degrees(rot));
                    l.text.setFillColor(baseC);
                    break;
                }
                case TextEffectType::Pulse: {
                    float s = 1.f + std::sin(l.localTime * 4.5f - static_cast<float>(i) * 0.25f) * 0.16f;
                    if (!e.popUp || l.scale <= e.popUpScaleEnd) {
                        l.text.setScale({s, s});
                        l.shadow.setScale({s, s});
                    }
                    l.text.setFillColor(baseC);
                    break;
                }
                case TextEffectType::Swing: {
                    float rot = std::sin(l.localTime * 4.f + static_cast<float>(i) * 0.4f) * 14.f;
                    l.text.setRotation(sf::degrees(rot));
                    l.shadow.setRotation(sf::degrees(rot));
                    l.text.setFillColor(baseC);
                    break;
                }
                case TextEffectType::Matrix: {
                    float flash = std::max(0.f, 1.f - l.localTime * 3.5f);
                    sf::Color mc(
                        static_cast<uint8_t>(200.f * flash + 40.f),
                        255,
                        static_cast<uint8_t>(200.f * flash + 90.f),
                        alphaByte
                    );
                    l.text.setFillColor(mc);
                    break;
                }
                case TextEffectType::Fire: {
                    float f = 0.5f + 0.5f * std::sin(l.localTime * 11.f + static_cast<float>(i) * 0.9f);
                    finalPos.y -= std::fabs(std::sin(l.localTime * 8.f + static_cast<float>(i) * 0.6f)) * 4.f;
                    sf::Color fc(255, static_cast<uint8_t>(90.f + f * 155.f), static_cast<uint8_t>(f * 45.f), alphaByte);
                    l.text.setFillColor(fc);
                    break;
                }
                case TextEffectType::Ice: {
                    float shimmer = 0.5f + 0.5f * std::sin(l.localTime * 5.f + static_cast<float>(i) * 0.7f);
                    sf::Color ic(static_cast<uint8_t>(140.f + shimmer * 115.f),
                                 static_cast<uint8_t>(220.f + shimmer * 35.f), 255, alphaByte);
                    l.text.setFillColor(ic);
                    break;
                }
                case TextEffectType::Spin: {
                    float rot = std::fmod(l.localTime * 160.f + static_cast<float>(i) * 25.f, 360.f);
                    l.text.setRotation(sf::degrees(rot));
                    l.shadow.setRotation(sf::degrees(rot));
                    l.text.setFillColor(baseC);
                    break;
                }
                case TextEffectType::Spiral: {
                    float ang = l.localTime * 5.f + static_cast<float>(i) * 0.45f;
                    finalPos.x += std::cos(ang) * 5.f;
                    finalPos.y += std::sin(ang) * 5.f;
                    l.text.setFillColor(baseC);
                    break;
                }
                case TextEffectType::Chromatic: {
                    float shift = 2.5f + std::sin(l.localTime * 7.f + static_cast<float>(i) * 0.4f) * 1.5f;
                    l.text.setFillColor(sf::Color(0, 255, 255, alphaByte));
                    l.shadow.setFillColor(sf::Color(255, 40, 120, alphaByte));
                    l.shadow.setPosition({finalPos.x + shift, finalPos.y});
                    break;
                }
                default:
                    if (e.type != TextEffectType::Custom) {
                        l.text.setFillColor(baseC);
                    }
                    break;
            }

            if (e.type != TextEffectType::Custom) {
                l.text.setPosition(finalPos);
            }

            if (eff == TextEffectType::Neon) {
                l.shadow.setPosition({finalPos.x - 1.f, finalPos.y - 1.f});
            } else if (eff == TextEffectType::Chromatic) {
                // Position déjà décalée pour l'aberration chromatique
            } else {
                l.shadow.setPosition({finalPos.x + e.dropShadowOffset.x, finalPos.y + e.dropShadowOffset.y});
                if (e.dropShadowOffset.x != 0.f || e.dropShadowOffset.y != 0.f) {
                    sf::Color sc = e.dropShadowColor;
                    sc.a = static_cast<uint8_t>((sc.a * alphaByte) / 255);
                    l.shadow.setFillColor(sc);
                }
                if (e.outlineThickness > 0.f) {
                    sf::Color oc = e.outlineColor;
                    oc.a = static_cast<uint8_t>((oc.a * alphaByte) / 255);
                    l.shadow.setOutlineColor(oc);
                    if (e.dropShadowOffset.x == 0.f && e.dropShadowOffset.y == 0.f) {
                        l.shadow.setFillColor(oc);
                    }
                }
            }
        }
    }
}

// =========================================================
// RENDER
// =========================================================
void TextEffect::render(sf::RenderWindow& window) {
    for (auto& pair : m_emitters) {
        TextEmitter& e = pair.second;
        if (!e.active) continue;
        const bool hasGlobalShadow = (e.outlineThickness > 0.f ||
                                      e.dropShadowOffset.x != 0.f ||
                                      e.dropShadowOffset.y != 0.f ||
                                      e.type == TextEffectType::Neon ||
                                      e.neon);
        sf::Vector2f cursorPos = e.position - e.origin;
        bool hasCursorPos = false;
        for (auto& l : e.letters) {
            if (!l.visible || l.text.getString().isEmpty()) continue;
            if (hasGlobalShadow || l.style.effect == TextEffectType::Neon || l.style.effect == TextEffectType::Chromatic || e.type == TextEffectType::Chromatic) {
                window.draw(l.shadow);
            }
            window.draw(l.text);
            cursorPos = {
                l.basePosition.x - l.glyphCenterOffset.x + std::max(l.advance, e.charSize * 0.25f) + 2.f,
                l.basePosition.y - l.glyphCenterOffset.y
            };
            hasCursorPos = true;
        }

        // Curseur actif en continu pendant la frappe (suit exactement chaque lettre écrite)
        if (e.showTypeCursor && e.font && !e.finished &&
            (e.type == TextEffectType::Typewriter || e.type == TextEffectType::Matrix)) {
            sf::Text cur(*e.font, std::string(1, e.typeCursorChar), e.charSize);
            cur.setPosition(hasCursorPos ? cursorPos : (e.position - e.origin + sf::Vector2f{0.f, 5.f}));
            cur.setFillColor(e.type == TextEffectType::Matrix ? sf::Color(80, 255, 130) : e.defaultColor);
            window.draw(cur);
        }
    }
}

// =========================================================
// UTILITAIRES
// =========================================================
sf::Color TextEffect::hsvToRgb(float h, float s, float v) {
    float c = v * s;
    float x = c * (1.f - std::fabs(std::fmod(h / 60.f, 2.f) - 1.f));
    float m = v - c;
    float r = 0.f, g = 0.f, b = 0.f;
    if (h < 60.f)       { r = c; g = x; }
    else if (h < 120.f) { r = x; g = c; }
    else if (h < 180.f) { g = c; b = x; }
    else if (h < 240.f) { g = x; b = c; }
    else if (h < 300.f) { r = x; b = c; }
    else                { r = c; b = x; }
    return sf::Color(
        static_cast<uint8_t>((r + m) * 255.f),
        static_cast<uint8_t>((g + m) * 255.f),
        static_cast<uint8_t>((b + m) * 255.f)
    );
}

sf::Color TextEffect::lerpColor(const sf::Color& a, const sf::Color& b, float t) {
    return sf::Color(
        static_cast<uint8_t>(a.r + (static_cast<int>(b.r) - static_cast<int>(a.r)) * t),
        static_cast<uint8_t>(a.g + (static_cast<int>(b.g) - static_cast<int>(a.g)) * t),
        static_cast<uint8_t>(a.b + (static_cast<int>(b.b) - static_cast<int>(a.b)) * t),
        static_cast<uint8_t>(a.a + (static_cast<int>(b.a) - static_cast<int>(a.a)) * t)
    );
}

} // namespace Effects
} // namespace win