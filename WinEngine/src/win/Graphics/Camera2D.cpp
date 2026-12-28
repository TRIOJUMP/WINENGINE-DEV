#include <win/Graphics/Camera2D.hpp>
#include <cstdlib>
#include <cmath>
#include <algorithm>

namespace win {

Camera2D::Camera2D(float width, float height){
    m_view     = sf::View({0.f, 0.f}, {width, height});
    m_baseSize = {width, height};
    m_position = {0.f, 0.f};
    m_target   = {0.f, 0.f};
}

sf::Vector2f Camera2D::computeMultiCenter() const {
    if(m_followTargets.empty()) return m_position;
    sf::Vector2f sum = {0.f, 0.f};
    for(const auto& t : m_followTargets) sum += t;
    return sum / (float)m_followTargets.size();
}

float Camera2D::computeMultiZoom() const {
    if(m_followTargets.size() < 2) return 1.f;
    float minX = m_followTargets[0].x, maxX = minX;
    float minY = m_followTargets[0].y, maxY = minY;
    for(const auto& t : m_followTargets){
        minX = std::min(minX, t.x); maxX = std::max(maxX, t.x);
        minY = std::min(minY, t.y); maxY = std::max(maxY, t.y);
    }
    float spanX  = (maxX - minX) + m_multiPadding * 2.f;
    float spanY  = (maxY - minY) + m_multiPadding * 2.f;
    float needed = std::max(spanX / m_baseSize.x, spanY / m_baseSize.y);
    return std::max(m_multiMinZoom, std::min(needed, m_multiMaxZoom));
}

void Camera2D::update(float dt){

    if(m_multiFollow && !m_followTargets.empty()){
        sf::Vector2f center = computeMultiCenter();
        m_position.x += (center.x - m_position.x) * m_lerpSpeed * dt;
        m_position.y += (center.y - m_position.y) * m_lerpSpeed * dt;
        float targetZoom = computeMultiZoom();
        m_targetZoom += (targetZoom - m_targetZoom) * m_zoomLerp * dt;
        m_targetZoom  = std::max(m_multiMinZoom, std::min(m_targetZoom, m_multiMaxZoom));
        m_view.setSize(m_baseSize * m_targetZoom);
        m_zoom = m_targetZoom;
    }
    else if(m_following){
        sf::Vector2f desiredPos = m_position;

        if(m_hasDeadzone){
            float halfW = m_baseSize.x * m_deadzone.size.x / 2.f;
            float halfH = m_baseSize.y * m_deadzone.size.y / 2.f;
            if(m_target.x < m_position.x - halfW) desiredPos.x = m_target.x + halfW;
            if(m_target.x > m_position.x + halfW) desiredPos.x = m_target.x - halfW;
            if(m_target.y < m_position.y - halfH) desiredPos.y = m_target.y + halfH;
            if(m_target.y > m_position.y + halfH) desiredPos.y = m_target.y - halfH;
        } else {
            desiredPos = m_target;
        }

        if(m_lookAhead){
            sf::Vector2f dir = m_target - m_prevTarget;
            float len = std::sqrt(dir.x*dir.x + dir.y*dir.y);
            if(len > 0.5f){
                sf::Vector2f norm    = dir / len;
                sf::Vector2f desired = norm * m_lookAheadDist;
                m_lookAheadOffset.x += (desired.x - m_lookAheadOffset.x) * m_lerpSpeed * 0.5f * dt;
                m_lookAheadOffset.y += (desired.y - m_lookAheadOffset.y) * m_lerpSpeed * 0.5f * dt;
            } else {
                m_lookAheadOffset.x += (0.f - m_lookAheadOffset.x) * m_lerpSpeed * dt;
                m_lookAheadOffset.y += (0.f - m_lookAheadOffset.y) * m_lerpSpeed * dt;
            }
            m_prevTarget = m_target;
            desiredPos  += m_lookAheadOffset;
        }

        m_position.x += (desiredPos.x - m_position.x) * m_lerpSpeed * dt;
        m_position.y += (desiredPos.y - m_position.y) * m_lerpSpeed * dt;
    }

    sf::Vector2f finalPos = m_position;

    if(m_shakeTimer > 0.f){
        m_shakeTimer -= dt;
        float ox = ((float)(rand() % 200) - 100.f) / 100.f * m_shakeIntensity;
        float oy = ((float)(rand() % 200) - 100.f) / 100.f * m_shakeIntensity;
        finalPos.x += ox;
        finalPos.y += oy;
    }

    if(m_hasBounds){
        sf::Vector2f half = m_view.getSize() / 2.f;
        if(finalPos.x - half.x < m_bounds.position.x)
            finalPos.x = m_bounds.position.x + half.x;
        if(finalPos.y - half.y < m_bounds.position.y)
            finalPos.y = m_bounds.position.y + half.y;
        if(finalPos.x + half.x > m_bounds.position.x + m_bounds.size.x)
            finalPos.x = m_bounds.position.x + m_bounds.size.x - half.x;
        if(finalPos.y + half.y > m_bounds.position.y + m_bounds.size.y)
            finalPos.y = m_bounds.position.y + m_bounds.size.y - half.y;
    }

    m_view.setCenter(finalPos);
}

void Camera2D::setPosition(float x, float y){
    m_position    = {x, y};
    m_following   = false;
    m_multiFollow = false;
}
void Camera2D::setPosition(const sf::Vector2f& pos){ setPosition(pos.x, pos.y); }
void Camera2D::move(float x, float y){ m_position.x += x; m_position.y += y; }
void Camera2D::move(const sf::Vector2f& o){ m_position += o; }
sf::Vector2f Camera2D::getPosition() const { return m_position; }

void Camera2D::follow(const sf::Vector2f& target){
    m_target      = target;
    m_following   = true;
    m_multiFollow = false;
}
void Camera2D::stopFollow(){ m_following = false; }
void Camera2D::setLerpSpeed(float s){ m_lerpSpeed = s; }

void Camera2D::setFollowTargets(const std::vector<sf::Vector2f>& targets){
    m_followTargets = targets;
    m_multiFollow   = true;
    m_following     = false;
}
void Camera2D::stopFollowMultiple(){
    m_multiFollow = false;
    m_followTargets.clear();
    m_view.setSize(m_baseSize);
    m_zoom       = 1.f;
    m_targetZoom = 1.f;
}
void Camera2D::setMultiPadding(float p){ m_multiPadding = p; }
void Camera2D::setMultiMaxZoom(float z){ m_multiMaxZoom = z; }
void Camera2D::setMultiMinZoom(float z){ m_multiMinZoom = z; }

bool Camera2D::shouldSplit() const {
    return m_multiFollow && m_targetZoom >= m_multiMaxZoom * 0.95f;
}

void Camera2D::setZoom(float zoom){
    m_zoom       = std::max(m_minZoom, std::min(zoom, m_maxZoom));
    m_targetZoom = m_zoom;
    m_view.setSize(m_baseSize * m_zoom);
}
void Camera2D::zoomIn(float amount)  { setZoom(m_zoom - amount); }
void Camera2D::zoomOut(float amount) { setZoom(m_zoom + amount); }
float Camera2D::getZoom() const      { return m_zoom; }
void Camera2D::setZoomLimits(float mn, float mx){ m_minZoom = mn; m_maxZoom = mx; }
void Camera2D::setZoomLerpSpeed(float s){ m_zoomLerp = s; }

void Camera2D::fixAspectRatio(float viewportW, float viewportH){
    // viewportW et viewportH sont les dimensions en pixels de la portion d'écran
    // On recalcule la taille de la vue pour que le ratio soit correct
    float ratio = viewportW / viewportH;
    // On garde la hauteur de base et on ajuste la largeur
    float newW = m_baseSize.y * ratio;
    m_view.setSize({newW, m_baseSize.y});
    m_baseSize.x = newW; // mettre à jour baseSize pour que zoom fonctionne
}

void Camera2D::enableDeadzone(float x, float y, float w, float h){
    m_deadzone    = sf::FloatRect({x - 0.5f, y - 0.5f}, {w, h});
    m_hasDeadzone = true;
}
void Camera2D::disableDeadzone(){ m_hasDeadzone = false; }

void Camera2D::enableLookAhead(float distance){
    m_lookAhead       = true;
    m_lookAheadDist   = distance;
    m_lookAheadOffset = {0.f, 0.f};
}
void Camera2D::disableLookAhead(){
    m_lookAhead       = false;
    m_lookAheadOffset = {0.f, 0.f};
}

void Camera2D::shake(float duration, float intensity){
    m_shakeTimer     = duration;
    m_shakeIntensity = intensity;
}

void Camera2D::setBounds(float x, float y, float w, float h){
    m_bounds    = sf::FloatRect({x, y}, {w, h});
    m_hasBounds = true;
}
void Camera2D::setBounds(const sf::FloatRect& b){
    m_bounds    = b;
    m_hasBounds = true;
}
void Camera2D::removeBounds(){ m_hasBounds = false; }

void Camera2D::moveTo(float x, float y, float speed){
    m_target      = {x, y};
    m_lerpSpeed   = speed;
    m_following   = true;
    m_multiFollow = false;
}
void Camera2D::moveTo(const sf::Vector2f& pos, float speed){ moveTo(pos.x, pos.y, speed); }

void Camera2D::setViewport(float left, float top, float w, float h){
    m_view.setViewport(sf::FloatRect({left, top}, {w, h}));
}
sf::FloatRect Camera2D::getViewport() const { return m_view.getViewport(); }

const sf::View& Camera2D::getView() const { return m_view; }
void Camera2D::apply(sf::RenderWindow& window){ window.setView(m_view); }

} // namespace win
