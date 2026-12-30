// win/Effects/TextEffect.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <functional>
#include <unordered_map>
#include <memory>
#include <cstdint>

namespace win {
    class AudioManager;
}

namespace win {
namespace Effects {

enum class TextEffectType {
    None,
    Typewriter,
    Wave,
    Shake,
    Rainbow,
    FadeIn,
    FadeOut,
    Bounce,
    Glitch,
    Neon,
    Gradient,
    Float,
    Pulse,
    Swing,
    Matrix,
    Fire,
    Ice,
    Spin,
    Spiral,
    Chromatic,
    Custom
};

struct LocalStyle {
    sf::Color      color       = sf::Color::White;
    TextEffectType effect      = TextEffectType::None;
    float          effectParam = 0.f;
    bool           hasColor    = false;
    float          scale       = 1.f;
    float          rotation    = 0.f;
};

struct TextLetter {
    sf::Text     text;
    sf::Text     shadow;
    sf::Vector2f basePosition;
    sf::Vector2f glyphCenterOffset = {0.f, 0.f};
    float        advance           = 0.f;
    sf::Color    baseColor   = sf::Color::White;
    float        alpha       = 255.f;
    bool         visible     = false;
    float        scale       = 1.f;
    float        rotation    = 0.f;
    LocalStyle   style;
    float        localTime   = 0.f;

    TextLetter() : text(getDummyFont(), "", 12), shadow(getDummyFont(), "", 12) {}
    TextLetter(const TextLetter&) = default;
    TextLetter& operator=(const TextLetter&) = default;
    TextLetter(TextLetter&&) = default;
    TextLetter& operator=(TextLetter&&) = default;

private:
    static sf::Font& getDummyFont() {
        static sf::Font font;
        return font;
    }
};

struct TextEmitter {
    std::string         name;
    std::string         rawContent;
    std::string         plainContent;
    sf::Font*           font                 = nullptr;
    unsigned int        charSize             = 24;
    sf::Color           defaultColor         = sf::Color::White;
    sf::Vector2f        position             = {0.f, 0.f};
    sf::Vector2f        origin               = {0.f, 0.f};

    float               letterSpacing        = 0.f;
    float               lineSpacing          = 0.f;
    sf::Color           outlineColor         = sf::Color::Transparent;
    float               outlineThickness     = 0.f;
    sf::Vector2f        dropShadowOffset     = {0.f, 0.f};
    sf::Color           dropShadowColor      = sf::Color::Transparent;

    TextEffectType      type                 = TextEffectType::None;
    bool                active               = true;
    bool                loop                 = false;
    float               speed                = 1.f;
    float               time                 = 0.f;
    float               typeTimer            = 0.f;
    int                 typeIndex            = 0;
    float               typeDelay            = 0.05f;
    bool                finished             = false;
    std::function<void()> onComplete;
    std::vector<TextLetter> letters;
    std::function<void(TextLetter&, int index, float time)> customUpdate;

    bool                popUp                = false;
    float               popUpDuration        = 0.2f;
    float               popUpScaleStart      = 1.5f;
    float               popUpScaleEnd        = 1.0f;

    bool                glitch               = false;
    float               glitchIntensity      = 0.1f;
    float               glitchTimer          = 0.f;
    bool                neon                 = false;
    sf::Color           neonColor            = sf::Color::Cyan;
    float               neonPulseSpeed       = 2.f;
    bool                gradient             = false;
    sf::Color           gradientStart        = sf::Color::Red;
    sf::Color           gradientEnd          = sf::Color::Blue;
    bool                gradientHorizontal   = true;

    bool                showTypeCursor       = false;
    char                typeCursorChar       = '_';

    win::AudioManager*  audioManager         = nullptr;
    std::string         typeSoundName        = "";
    bool                playTypeSound        = false;

    int                 lineWrapWidth        = 0;
    bool                autoNewLine          = false;

    TextEmitter() = default;
    TextEmitter(const TextEmitter&) = delete;
    TextEmitter(TextEmitter&& other) noexcept;
    TextEmitter& operator=(TextEmitter&& other) noexcept;
};

class TextEffect {
private:
    std::unordered_map<std::string, TextEmitter> m_emitters;
    float m_globalTime = 0.f;

    void parseAndBuildLetters(TextEmitter& e);
    std::vector<std::string> wrapText(const std::string& text, sf::Font& font, unsigned int charSize, int maxWidth);

    void updateTypewriter(TextEmitter& e, float dt);
    void updateFadeIn(TextEmitter& e, float dt);
    void updateFadeOut(TextEmitter& e, float dt);
    void updatePopup(TextEmitter& e, float dt);

    sf::Color hsvToRgb(float h, float s, float v);
    sf::Color lerpColor(const sf::Color& a, const sf::Color& b, float t);

public:
    TextEffect();
    ~TextEffect();

    void addText(const std::string& name, const std::string& content, sf::Font& font,
                 unsigned int charSize = 24, const sf::Color& color = sf::Color::White,
                 const sf::Vector2f& pos = {0.f, 0.f}, TextEffectType type = TextEffectType::None,
                 bool autoWrap = false, int wrapWidth = 500);

    void removeText(const std::string& name);
    TextEmitter& getText(const std::string& name);
    void clear();

    void setType(const std::string& name, TextEffectType type);
    void setContent(const std::string& name, const std::string& content);
    void setPosition(const std::string& name, const sf::Vector2f& pos);
    void setOrigin(const std::string& name, const sf::Vector2f& origin);
    void centerOrigin(const std::string& name);
    void setColor(const std::string& name, const sf::Color& color);
    void setSpeed(const std::string& name, float speed);
    void setLoop(const std::string& name, bool loop);
    void setActive(const std::string& name, bool active);
    void setTypeDelay(const std::string& name, float delay);
    void setTypeCursor(const std::string& name, bool enable, char cursorChar = '_');
    void setOnComplete(const std::string& name, std::function<void()> cb);
    void restart(const std::string& name);
    bool isFinished(const std::string& name) const;
    void setCustomUpdate(const std::string& name, std::function<void(TextLetter&, int, float)> updateFunc);
    void setLineWrap(const std::string& name, int width, bool autoNewLine = true);

    void setLetterSpacing(const std::string& name, float spacing);
    void setLineSpacing(const std::string& name, float spacing);
    void setOutline(const std::string& name, const sf::Color& color, float thickness);
    void setDropShadow(const std::string& name, const sf::Vector2f& offset, const sf::Color& color);
    void setPopUp(const std::string& name, bool enable, float duration = 0.2f, float startScale = 1.5f);
    void setTypeSound(const std::string& name, win::AudioManager& audioManager, const std::string& soundName);
    void setGlitch(const std::string& name, bool enable, float intensity = 0.1f);
    void setNeon(const std::string& name, bool enable, const sf::Color& color = sf::Color::Cyan, float pulseSpeed = 2.f);
    void setGradient(const std::string& name, bool enable, const sf::Color& start, const sf::Color& end, bool horizontal = true);

    void update(float dt);
    void render(sf::RenderWindow& window);
};

} // namespace Effects
} // namespace win