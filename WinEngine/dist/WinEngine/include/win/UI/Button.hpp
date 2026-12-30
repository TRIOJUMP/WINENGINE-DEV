// win/UI/Button.hpp
#pragma once
#include <SFML/Graphics.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Effects/ParticleSystem.hpp>
#include <functional>
#include <string>

namespace win {

// Texture factice
inline sf::Texture& getDummyTexture() {
    static sf::Texture dummy;
    static bool initialized = false;
    if (!initialized) {
        (void)dummy.resize({1, 1});
        initialized = true;
    }
    return dummy;
}

namespace detail {
// État PARTAGÉ par tous les boutons. Avant, chaque bouton avait son propre état de curseur et le remettait à
// "normal" en quittant son survol : selon l'ordre de mise à jour, passer d'un bouton à un autre pouvait laisser
// le curseur en "normal" alors qu'on était sur le second bouton.
inline std::string& sharedCursorState() { static std::string state = "normal"; return state; }
inline int& hoverCount() { static int count = 0; return count; }

// Compte les boutons actuellement survolés. Une copie/un déplacement ne compte pas comme "survolé".
struct HoverToken {
    bool on = false;
    HoverToken() = default;
    HoverToken(const HoverToken&) {}
    HoverToken& operator=(const HoverToken&) { return *this; }
    ~HoverToken() { set(false); }
    void set(bool value) {
        if (value == on) return;
        on = value;
        hoverCount() += value ? 1 : -1;
    }
};
} // namespace detail

enum class HoverEffect {
    None,
    ColorDim,
    TextureChange,
    Shader
};

class Button {
private:
    sf::Sprite m_sprite;
    const sf::Texture* m_normalTexture  = nullptr;
    const sf::Texture* m_hoverTexture   = nullptr;
    const sf::Texture* m_pressedTexture = nullptr;

    HoverEffect m_hoverEffect = HoverEffect::ColorDim;
    sf::Shader* m_shader      = nullptr;

    std::string m_hoverSound = "";
    std::string m_clickSound = "";
    std::function<void()> m_onClickCallback = nullptr;

    // Gestion du curseur
    sf::Sprite* m_cursorSprite = nullptr;
    const sf::Texture* m_cursorNormal  = nullptr;
    const sf::Texture* m_cursorHover   = nullptr;
    const sf::Texture* m_cursorPressed = nullptr;

    // Callback optionnel
    std::function<void(const std::string&)> m_onCursorChange = nullptr;

    // --- Gestion des particules ---
    win::Effects::ParticleSystem* m_particleSystem = nullptr;
    std::string m_particleEmitterName;
    int m_particleBurstCount = 20;
    bool m_continuousParticles = false;   // <-- NOUVEAU

    bool m_isHovered           = false;
    bool m_wasHoveredLastFrame = false;
    bool m_isPressed           = false;
    bool m_wasClickedLastFrame = false;

    detail::HoverToken m_hoverToken;

    void applyTexture(const sf::Texture& tex, bool resetRect = true) {
        m_sprite.setTexture(tex, resetRect);
        sf::FloatRect bounds = m_sprite.getLocalBounds();
        m_sprite.setOrigin({bounds.size.x / 2.f, bounds.size.y / 2.f});
    }

    void setCursorState(const std::string& state) {
        std::string& shared = detail::sharedCursorState();
        if (shared == state) return;
        shared = state;

        if (m_cursorSprite) {
            const sf::Texture* tex = nullptr;
            if (state == "hover") tex = m_cursorHover;
            else if (state == "pressed") tex = m_cursorPressed;
            else tex = m_cursorNormal;
            if (tex) {
                m_cursorSprite->setTexture(*tex);
            }
        }

        if (m_onCursorChange) {
            m_onCursorChange(state);
        }
    }

public:
    Button() : m_sprite(getDummyTexture()) {
        sf::FloatRect bounds = m_sprite.getLocalBounds();
        m_sprite.setOrigin({bounds.size.x / 2.f, bounds.size.y / 2.f});
    }

    void init(const sf::Texture& normalTex, sf::Vector2f position) {
        m_normalTexture = &normalTex;
        applyTexture(*m_normalTexture, true);
        m_sprite.setPosition(position);
        setCursorState("normal");
    }

    void setHoverTexture(const sf::Texture& hoverTex) {
        m_hoverTexture = &hoverTex;
        m_hoverEffect = HoverEffect::TextureChange;
    }

    void setPressedTexture(const sf::Texture& pressedTex) {
        m_pressedTexture = &pressedTex;
    }

    void setHoverShader(sf::Shader& shader) {
        m_shader = &shader;
        m_hoverEffect = HoverEffect::Shader;
    }

    void setHoverEffect(HoverEffect effect) {
        m_hoverEffect = effect;
    }

    void setSounds(const std::string& hoverSoundId, const std::string& clickSoundId) {
        m_hoverSound = hoverSoundId;
        m_clickSound = clickSoundId;
    }

    void setOnClick(std::function<void()> callback) {
        m_onClickCallback = std::move(callback);
    }

    // --- Gestion du curseur ---
    void setCursorSprite(sf::Sprite& cursorSprite,
                         const sf::Texture& normal,
                         const sf::Texture& hover,
                         const sf::Texture& pressed) {
        m_cursorSprite = &cursorSprite;
        m_cursorNormal = &normal;
        m_cursorHover = &hover;
        m_cursorPressed = &pressed;
        if (m_cursorSprite && m_cursorNormal) {
            m_cursorSprite->setTexture(*m_cursorNormal);
        }
        detail::sharedCursorState() = "normal";
    }

    const sf::Texture* getCursorNormal() const   { return m_cursorNormal; }
    const sf::Texture* getCursorHover() const    { return m_cursorHover; }
    const sf::Texture* getCursorPressed() const  { return m_cursorPressed; }
    sf::Sprite* getCursorSprite() const          { return m_cursorSprite; }

    void setCursorChangeCallback(std::function<void(const std::string&)> callback) {
        m_onCursorChange = callback;
    }

    // --- Gestion des particules ---
    void setParticleEffect(win::Effects::ParticleSystem& system, const std::string& emitterName) {
        m_particleSystem = &system;
        m_particleEmitterName = emitterName;
    }

    void setParticleBurstCount(int count) {
        m_particleBurstCount = count;
    }

    // NOUVEAU : Active/d�sactive le mode continu
    void setParticleContinuous(bool continuous) {
        m_continuousParticles = continuous;
    }

    // --- Mise � jour ---
    // Version testable : l'état du clic est fourni (utile aussi si le clic vient de l'InputManager).
    void update(const sf::Vector2f& mouseWorldPos, win::AudioManager& audio, bool isLeftClickingNow) {
        bool wasHovered = m_isHovered;
        m_isHovered = m_sprite.getGlobalBounds().contains(mouseWorldPos);
        m_hoverToken.set(m_isHovered);

        if (m_isHovered && !wasHovered) {
            if (!m_hoverSound.empty()) {
                audio.play(m_hoverSound);
            }
            setCursorState("hover");
        }

        // Gestion du clic et des particules
        if (m_isHovered && isLeftClickingNow) {
            // Premier clic (front montant)
            if (!m_wasClickedLastFrame) {
                if (!m_clickSound.empty()) {
                    audio.play(m_clickSound);
                }
                if (m_onClickCallback) {
                    m_onClickCallback();
                }

                // Burst initial (meme en mode continu, pour l'explosion)
                if (m_particleSystem && !m_particleEmitterName.empty()) {
                    m_particleSystem->setPosition(m_particleEmitterName, m_sprite.getPosition());
                    m_particleSystem->burst(m_particleEmitterName, m_particleBurstCount);
                }

                setCursorState("pressed");
            }
            m_isPressed = true;

            // Mode continu : emission a chaque frame tant que presse
            if (m_continuousParticles && m_particleSystem && !m_particleEmitterName.empty()) {
                m_particleSystem->setPosition(m_particleEmitterName, m_sprite.getPosition());
                m_particleSystem->burst(m_particleEmitterName, 2); // ajustez le nombre
            }
        } else {
            m_isPressed = false;
        }

        // Changement de texture du bouton
        if (m_isHovered) {
            if (isLeftClickingNow) {
                if (m_pressedTexture) {
                    applyTexture(*m_pressedTexture, true);
                }
            } else {
                // Clic relâché alors qu'on est encore sur le bouton : le curseur repasse en "hover"
                // (avant, il restait en "pressed" jusqu'à ce qu'on quitte le bouton).
                setCursorState("hover");

                if (m_hoverEffect == HoverEffect::ColorDim) {
                    m_sprite.setColor(sf::Color(180, 180, 180, 255));
                    if (m_normalTexture) applyTexture(*m_normalTexture, true);
                } else if (m_hoverEffect == HoverEffect::TextureChange && m_hoverTexture) {
                    m_sprite.setColor(sf::Color::White);
                    applyTexture(*m_hoverTexture, true);
                } else {
                    m_sprite.setColor(sf::Color::White);
                    if (m_normalTexture) applyTexture(*m_normalTexture, true);
                }
            }
        } else {
            m_sprite.setColor(sf::Color::White);
            if (m_normalTexture) applyTexture(*m_normalTexture, true);
            // On ne remet le curseur en "normal" que si AUCUN autre bouton n'est survolé.
            if (wasHovered && detail::hoverCount() == 0) {
                setCursorState("normal");
            }
        }

        m_wasHoveredLastFrame = m_isHovered;
        m_wasClickedLastFrame = isLeftClickingNow;
    }

    void update(const sf::Vector2f& mouseWorldPos, win::AudioManager& audio) {
        update(mouseWorldPos, audio, sf::Mouse::isButtonPressed(sf::Mouse::Button::Left));
    }

    // Surcharge : mise � jour avec fen�tre (conversion automatique)
    void update(sf::RenderWindow& window, win::AudioManager& audio) {
        sf::Vector2i pixelPos = sf::Mouse::getPosition(window);
        sf::Vector2f worldPos = window.mapPixelToCoords(pixelPos);

        if (m_cursorSprite) {
            m_cursorSprite->setPosition(worldPos);
        }

        update(worldPos, audio);
    }

    void render(sf::RenderWindow& window) {
        if (m_isHovered && !m_isPressed && m_hoverEffect == HoverEffect::Shader && m_shader) {
            sf::RenderStates states;
            states.shader = m_shader;
            window.draw(m_sprite, states);
        } else {
            window.draw(m_sprite);
        }
    }

    sf::Sprite& getSprite() { return m_sprite; }
    bool isHovered() const { return m_isHovered; }
    bool isPressed() const { return m_isPressed; }
};

} // namespace win
