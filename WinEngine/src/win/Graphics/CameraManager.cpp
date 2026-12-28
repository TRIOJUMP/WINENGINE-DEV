#include <win/Graphics/CameraManager.hpp>
#include <cmath>
#include <algorithm>

namespace win {

float CameraManager::distanceBetweenPlayers() const {
    if(m_playerPositions.size() < 2) return 0.f;
    float maxDist = 0.f;
    for(size_t i = 0; i < m_playerPositions.size(); i++){
        for(size_t j = i+1; j < m_playerPositions.size(); j++){
            float dx = m_playerPositions[i].x - m_playerPositions[j].x;
            float dy = m_playerPositions[i].y - m_playerPositions[j].y;
            maxDist  = std::max(maxDist, std::sqrt(dx*dx + dy*dy));
        }
    }
    return maxDist;
}

void CameraManager::addCamera(const std::string& name, float width, float height){
    m_cameras[name] = std::make_unique<Camera2D>(width, height);
    if(m_active.empty()) m_active = name;
}

void CameraManager::removeCamera(const std::string& name){
    m_cameras.erase(name);
    if(m_active == name) m_active = "";
}

Camera2D& CameraManager::getCamera(const std::string& name){
    return *m_cameras.at(name);
}

void CameraManager::setActive(const std::string& name){ m_active = name; }
Camera2D& CameraManager::getActive(){ return *m_cameras.at(m_active); }
bool CameraManager::hasCamera(const std::string& name) const {
    return m_cameras.count(name) > 0;
}

void CameraManager::setupSinglePlayer(float width, float height){
    m_screenW = width; m_screenH = height;
    m_splitType = SplitScreenType::None;
    m_cameras.clear();
    addCamera("Player1", width, height);
    getCamera("Player1").setViewport(0.f, 0.f, 1.f, 1.f);
    m_active = "Player1";
}

void CameraManager::setupTwoPlayers(float width, float height, SplitScreenType type){
    m_screenW = width; m_screenH = height;
    m_splitType = type;
    m_cameras.clear();

    if(type == SplitScreenType::Horizontal){
        // Haut/Bas — chaque caméra a la largeur pleine et la moitié de hauteur
        addCamera("Player1", width, height / 2.f);
        addCamera("Player2", width, height / 2.f);
        getCamera("Player1").setViewport(0.f, 0.f,  1.f, 0.5f);
        getCamera("Player2").setViewport(0.f, 0.5f, 1.f, 0.5f);
        // Ratio : largeur pleine / demi-hauteur
        getCamera("Player1").fixAspectRatio(width, height / 2.f);
        getCamera("Player2").fixAspectRatio(width, height / 2.f);
    } else {
        // Gauche/Droite — chaque caméra a la moitié de largeur et la hauteur pleine
        addCamera("Player1", width / 2.f, height);
        addCamera("Player2", width / 2.f, height);
        getCamera("Player1").setViewport(0.f,  0.f, 0.5f, 1.f);
        getCamera("Player2").setViewport(0.5f, 0.f, 0.5f, 1.f);
        // Ratio : demi-largeur / hauteur pleine — pas besoin de fix, déjà correct
        // car on a passé width/2 au constructeur
    }
    m_active = "Player1";
}

void CameraManager::setupThreePlayers(float width, float height, SplitScreenType type){
    m_screenW = width; m_screenH = height;
    m_splitType = type;
    m_cameras.clear();

    if(type == SplitScreenType::ThreeBottom){
        addCamera("Player1", width,       height / 2.f);
        addCamera("Player2", width / 2.f, height / 2.f);
        addCamera("Player3", width / 2.f, height / 2.f);
        getCamera("Player1").setViewport(0.25f, 0.f,  0.5f, 0.5f);
        getCamera("Player2").setViewport(0.f,   0.5f, 0.5f, 0.5f);
        getCamera("Player3").setViewport(0.5f,  0.5f, 0.5f, 0.5f);
        getCamera("Player1").fixAspectRatio(width / 2.f, height / 2.f);
        getCamera("Player2").fixAspectRatio(width / 2.f, height / 2.f);
        getCamera("Player3").fixAspectRatio(width / 2.f, height / 2.f);
    } else {
        addCamera("Player1", width / 2.f, height / 2.f);
        addCamera("Player2", width / 2.f, height / 2.f);
        addCamera("Player3", width,       height / 2.f);
        getCamera("Player1").setViewport(0.f,   0.f,  0.5f, 0.5f);
        getCamera("Player2").setViewport(0.5f,  0.f,  0.5f, 0.5f);
        getCamera("Player3").setViewport(0.25f, 0.5f, 0.5f, 0.5f);
        getCamera("Player1").fixAspectRatio(width / 2.f, height / 2.f);
        getCamera("Player2").fixAspectRatio(width / 2.f, height / 2.f);
        getCamera("Player3").fixAspectRatio(width / 2.f, height / 2.f);
    }
    m_active = "Player1";
}

void CameraManager::setupFourPlayers(float width, float height){
    m_screenW = width; m_screenH = height;
    m_splitType = SplitScreenType::Quad;
    m_cameras.clear();

    addCamera("Player1", width / 2.f, height / 2.f);
    addCamera("Player2", width / 2.f, height / 2.f);
    addCamera("Player3", width / 2.f, height / 2.f);
    addCamera("Player4", width / 2.f, height / 2.f);
    getCamera("Player1").setViewport(0.f,  0.f,  0.5f, 0.5f);
    getCamera("Player2").setViewport(0.5f, 0.f,  0.5f, 0.5f);
    getCamera("Player3").setViewport(0.f,  0.5f, 0.5f, 0.5f);
    getCamera("Player4").setViewport(0.5f, 0.5f, 0.5f, 0.5f);
    // Quad — chaque caméra est un carré — pas besoin de fix si ratio est 1:1
    // Si l'écran n'est pas carré, corriger
    getCamera("Player1").fixAspectRatio(width / 2.f, height / 2.f);
    getCamera("Player2").fixAspectRatio(width / 2.f, height / 2.f);
    getCamera("Player3").fixAspectRatio(width / 2.f, height / 2.f);
    getCamera("Player4").fixAspectRatio(width / 2.f, height / 2.f);
    m_active = "Player1";
}

void CameraManager::enableDynamicSplit(float width, float height,
                                        float splitThreshold, float mergeThreshold){
    m_screenW         = width;
    m_screenH         = height;
    m_dynamicSplit    = true;
    m_isSplit         = false;
    m_splitTransition = 0.f;
    m_splitThreshold  = splitThreshold;
    m_mergeThreshold  = mergeThreshold;
    m_splitType       = SplitScreenType::Dynamic;

    m_cameras.clear();
    addCamera("Player1", width, height);
    getCamera("Player1").setViewport(0.f, 0.f, 1.f, 1.f);
    m_active = "Player1";
}

void CameraManager::disableDynamicSplit(){
    m_dynamicSplit = false;
    m_isSplit      = false;
    setupSinglePlayer(m_screenW, m_screenH);
}

void CameraManager::updateDynamicSplit(const std::vector<sf::Vector2f>& playerPositions,
                                        float dt){
    if(!m_dynamicSplit || playerPositions.size() < 2) return;

    m_playerPositions = playerPositions;
    float dist = distanceBetweenPlayers();

    if(!m_isSplit && dist > m_splitThreshold){
        m_isSplit = true;
        if(!hasCamera("Player2"))
            addCamera("Player2", m_screenW / 2.f, m_screenH);
        getCamera("Player1").setViewport(0.f,  0.f, 0.5f, 1.f);
        getCamera("Player2").setViewport(0.5f, 0.f, 0.5f, 1.f);
        // Corriger le ratio des deux caméras
        getCamera("Player1").fixAspectRatio(m_screenW / 2.f, m_screenH);
        getCamera("Player2").fixAspectRatio(m_screenW / 2.f, m_screenH);
        if(m_onSplitChanged) m_onSplitChanged(true);
    }
    else if(m_isSplit && dist < m_mergeThreshold){
        m_isSplit = false;
        removeCamera("Player2");
        getCamera("Player1").setViewport(0.f, 0.f, 1.f, 1.f);
        // Remettre le ratio plein écran
        getCamera("Player1").fixAspectRatio(m_screenW, m_screenH);
        if(m_onSplitChanged) m_onSplitChanged(false);
    }

    float targetTransition = m_isSplit ? 1.f : 0.f;
    m_splitTransition += (targetTransition - m_splitTransition) * m_splitTransitionSpeed * dt;

    if(m_isSplit){
        getCamera("Player1").follow(playerPositions[0]);
        getCamera("Player2").follow(playerPositions[1]);
    } else {
        getCamera("Player1").setFollowTargets(playerPositions);
    }
}

void CameraManager::update(float dt){
    for(auto& pair : m_cameras)
        pair.second->update(dt);
}

void CameraManager::apply(const std::string& name, sf::RenderWindow& window){
    if(m_cameras.count(name))
        m_cameras.at(name)->apply(window);
}

void CameraManager::applyAll(sf::RenderWindow& window){
    for(auto& pair : m_cameras)
        pair.second->apply(window);
}

size_t CameraManager::getCount() const { return m_cameras.size(); }

} // namespace win
