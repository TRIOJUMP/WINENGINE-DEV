#pragma once

#include <win/Graphics/MapLoader.hpp>

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

namespace win::tools {

class TiledMapViewport {
public:
    void configure(const sf::FloatRect& screenBounds, sf::Vector2f mapSize) noexcept {
        m_screenBounds = screenBounds;
        m_mapSize = mapSize;
        m_mapCenter = {0.f, 0.f};
        const float widthScale = mapSize.x > 0.f
            ? screenBounds.size.x / mapSize.x : 1.f;
        const float heightScale = mapSize.y > 0.f
            ? screenBounds.size.y / mapSize.y : 1.f;
        m_fitScale = std::max(0.001f, std::min(widthScale, heightScale));
    }

    sf::Vector2f screenToWorld(sf::Vector2f screen) const noexcept {
        const float scale = combinedScale();
        const sf::Vector2f screenCenter{
            m_screenBounds.position.x + m_screenBounds.size.x * 0.5f,
            m_screenBounds.position.y + m_screenBounds.size.y * 0.5f
        };
        return {
            m_mapCenter.x + (screen.x - screenCenter.x - m_pan.x) / scale,
            m_mapCenter.y + (screen.y - screenCenter.y - m_pan.y) / scale
        };
    }

    sf::Vector2f worldToScreen(sf::Vector2f world) const noexcept {
        const float scale = combinedScale();
        const sf::Vector2f screenCenter{
            m_screenBounds.position.x + m_screenBounds.size.x * 0.5f,
            m_screenBounds.position.y + m_screenBounds.size.y * 0.5f
        };
        return {
            screenCenter.x + m_pan.x + (world.x - m_mapCenter.x) * scale,
            screenCenter.y + m_pan.y + (world.y - m_mapCenter.y) * scale
        };
    }

    bool contains(sf::Vector2f screen) const noexcept {
        return screen.x >= m_screenBounds.position.x &&
               screen.y >= m_screenBounds.position.y &&
               screen.x < m_screenBounds.position.x + m_screenBounds.size.x &&
               screen.y < m_screenBounds.position.y + m_screenBounds.size.y;
    }

    void panBy(sf::Vector2f screenDelta) noexcept {
        if (std::isfinite(screenDelta.x) && std::isfinite(screenDelta.y)) {
            m_pan.x += screenDelta.x;
            m_pan.y += screenDelta.y;
        }
    }

    void zoomAt(sf::Vector2f screen, float factor) noexcept {
        if (!contains(screen) || !std::isfinite(factor) || factor <= 0.f) {
            return;
        }
        const sf::Vector2f anchor = screenToWorld(screen);
        m_zoom = std::clamp(m_zoom * factor, 0.05f, 16.f);
        const float scale = combinedScale();
        const sf::Vector2f screenCenter{
            m_screenBounds.position.x + m_screenBounds.size.x * 0.5f,
            m_screenBounds.position.y + m_screenBounds.size.y * 0.5f
        };
        m_pan = {
            screen.x - screenCenter.x - (anchor.x - m_mapCenter.x) * scale,
            screen.y - screenCenter.y - (anchor.y - m_mapCenter.y) * scale
        };
    }

    void reset() noexcept {
        m_pan = {};
        m_zoom = 1.f;
    }

    void fitToMap() noexcept {
        m_zoom = 1.f;
        const float scale = combinedScale();
        m_pan = {-m_mapSize.x * 0.5f * scale, -m_mapSize.y * 0.5f * scale};
    }

    sf::Vector2f getViewSize() const noexcept {
        const float scale = combinedScale();
        return {m_screenBounds.size.x / scale, m_screenBounds.size.y / scale};
    }

    sf::Vector2f getViewCenter() const noexcept {
        const float scale = combinedScale();
        return {m_mapCenter.x - m_pan.x / scale,
                m_mapCenter.y - m_pan.y / scale};
    }

    float getScale() const noexcept { return combinedScale(); }
    float getZoom() const noexcept { return m_zoom; }
    sf::Vector2f getPan() const noexcept { return m_pan; }

private:
    sf::FloatRect m_screenBounds{{0.f, 0.f}, {1.f, 1.f}};
    sf::Vector2f m_mapSize{1.f, 1.f};
    sf::Vector2f m_mapCenter{0.f, 0.f};
    sf::Vector2f m_pan{};
    float m_fitScale = 1.f;
    float m_zoom = 1.f;

    float combinedScale() const noexcept {
        return std::max(0.001f, m_fitScale * m_zoom);
    }
};

class TiledMapWorkspace {
public:
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool reload(std::string* error = nullptr);
    bool addEntity(const std::string& name, const std::string& entityType,
                   const sf::Vector2f& localPosition, std::string* error = nullptr);
    bool addEntityWithAsset(const std::string& name, const std::string& entityType,
                            const std::string& assetRef,
                            const sf::Vector2f& localPosition,
                            std::string* error = nullptr);
    bool removeEntity(std::size_t index);
    bool save(std::string* error = nullptr) const;

    bool isLoaded() const { return !m_path.empty() && m_map.isLoaded(); }
    const std::filesystem::path& getPath() const { return m_path; }
    MapLoader& getMap() { return m_map; }
    const MapLoader& getMap() const { return m_map; }
    const std::vector<MapObject>& getRuntimeEntities() const { return m_runtimeEntities; }

private:
    MapLoader m_map;
    std::filesystem::path m_path;
    std::vector<MapObject> m_runtimeEntities;
};

} // namespace win::tools
