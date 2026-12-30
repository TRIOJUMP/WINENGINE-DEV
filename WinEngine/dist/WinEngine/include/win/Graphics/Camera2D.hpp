#pragma once
#include <SFML/Graphics.hpp>
#include <vector>

namespace win {

class Camera2D {
private:
    sf::View     m_view;
    sf::Vector2f m_target;
    sf::Vector2f m_position;
    sf::Vector2f m_baseSize;
    float        m_zoom       = 1.f;
    float        m_targetZoom = 1.f;
    float        m_minZoom    = 0.5f;
    float        m_maxZoom    = 3.f;
    float        m_zoomLerp   = 3.f;
    float        m_lerpSpeed  = 5.f;
    bool         m_following  = false;

    std::vector<sf::Vector2f> m_followTargets;
    bool  m_multiFollow  = false;
    float m_multiPadding = 100.f;
    float m_multiMaxZoom = 2.5f;
    float m_multiMinZoom = 0.5f;

    bool          m_hasDeadzone = false;
    sf::FloatRect m_deadzone;

    bool         m_lookAhead      = false;
    float        m_lookAheadDist  = 80.f;
    sf::Vector2f m_lookAheadOffset;
    sf::Vector2f m_prevTarget;

    float m_shakeIntensity = 0.f;
    float m_shakeTimer     = 0.f;

    bool          m_hasBounds = false;
    sf::FloatRect m_bounds;

    sf::Vector2f computeMultiCenter() const;
    float        computeMultiZoom()   const;

public:
    Camera2D(float width, float height);

    void update(float dt);

    void         setPosition(float x, float y);
    void         setPosition(const sf::Vector2f& pos);
    void         move(float x, float y);
    void         move(const sf::Vector2f& offset);
    sf::Vector2f getPosition() const;

    void follow(const sf::Vector2f& target);
    void stopFollow();
    void setLerpSpeed(float speed);

    void setFollowTargets(const std::vector<sf::Vector2f>& targets);
    void stopFollowMultiple();
    void setMultiPadding(float padding);
    void setMultiMaxZoom(float maxZoom);
    void setMultiMinZoom(float minZoom);

    void  setZoom(float zoom);
    void  zoomIn(float amount);
    void  zoomOut(float amount);
    float getZoom() const;
    void  setZoomLimits(float minZoom, float maxZoom);
    void  setZoomLerpSpeed(float speed);

    // Corrige le ratio après un changement de viewport
    // Appelle après setViewport() en split screen
    void fixAspectRatio(float viewportW, float viewportH);

    void enableDeadzone(float x, float y, float w, float h);
    void disableDeadzone();

    void enableLookAhead(float distance = 80.f);
    void disableLookAhead();

    void shake(float duration, float intensity);

    void setBounds(float x, float y, float width, float height);
    void setBounds(const sf::FloatRect& bounds);
    void removeBounds();

    void moveTo(float x, float y, float speed);
    void moveTo(const sf::Vector2f& pos, float speed);

    void          setViewport(float left, float top, float width, float height);
    sf::FloatRect getViewport() const;

    const sf::View& getView() const;
    void            apply(sf::RenderWindow& window);

    bool isFollowingMultiple() const { return m_multiFollow; }
    bool shouldSplit() const;
};

} // namespace win
