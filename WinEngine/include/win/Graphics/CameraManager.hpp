#pragma once
#include <win/Graphics/Camera2D.hpp>
#include <map>
#include <string>
#include <memory>
#include <vector>
#include <functional>

namespace win {

enum class SplitScreenType {
    None,
    Horizontal,
    Vertical,
    Quad,
    ThreeTop,
    ThreeBottom,
    Dynamic
};

class CameraManager {
private:
    std::map<std::string, std::unique_ptr<Camera2D>> m_cameras;
    std::string     m_active;
    float           m_screenW           = 1920.f;
    float           m_screenH           = 1080.f;
    SplitScreenType m_splitType         = SplitScreenType::None;

    bool  m_dynamicSplit         = false;
    bool  m_isSplit              = false;
    float m_splitThreshold       = 600.f;
    float m_mergeThreshold       = 400.f;
    float m_splitTransition      = 0.f;
    float m_splitTransitionSpeed = 2.f;
    std::vector<sf::Vector2f> m_playerPositions;
    std::function<void(bool)> m_onSplitChanged;

    float distanceBetweenPlayers() const;

public:
    CameraManager() = default;

    void      addCamera(const std::string& name, float width, float height);
    void      removeCamera(const std::string& name);
    Camera2D& getCamera(const std::string& name);
    void      setActive(const std::string& name);
    Camera2D& getActive();
    bool      hasCamera(const std::string& name) const;

    void setupSinglePlayer(float width, float height);
    void setupTwoPlayers(float width, float height,
                         SplitScreenType type = SplitScreenType::Vertical);
    void setupThreePlayers(float width, float height,
                           SplitScreenType type = SplitScreenType::ThreeTop);
    void setupFourPlayers(float width, float height);

    void enableDynamicSplit(float width, float height,
                             float splitThreshold = 600.f,
                             float mergeThreshold = 400.f);
    void disableDynamicSplit();
    void updateDynamicSplit(const std::vector<sf::Vector2f>& playerPositions, float dt);

    bool isSplit()   const { return m_isSplit; }
    bool isDynamic() const { return m_dynamicSplit; }

    void setOnSplitChanged(std::function<void(bool)> cb){ m_onSplitChanged = cb; }

    void update(float dt);
    void apply(const std::string& name, sf::RenderWindow& window);
    void applyAll(sf::RenderWindow& window);
    size_t getCount() const;
};

} // namespace win
