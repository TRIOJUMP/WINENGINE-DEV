// win/Effects/ParallaxSystem.cpp
#include <win/Effects/ParallaxSystem.hpp>
#include <win/Utils/Logger.hpp>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <chrono>

namespace win {
namespace Effects {

ParallaxSystem::ParallaxSystem() {
    WIN_LOG_INFO("ParallaxSystem created");
}

ParallaxSystem::~ParallaxSystem() {
    WIN_LOG_INFO("ParallaxSystem destroyed");
}

void ParallaxSystem::setCamera(Camera2D& camera) {
    m_camera = &camera;
    m_cameraPosition = camera.getPosition();
    m_cameraZoom = camera.getZoom();
}

void ParallaxSystem::setCameraPosition(const sf::Vector2f& pos, float zoom) {
    m_cameraPosition = pos;
    m_cameraZoom = std::max(0.05f, zoom);
}

void ParallaxSystem::setResourceManager(ResourceManager& manager) {
    m_resourceManager = &manager;
}

void ParallaxSystem::setTimerManager(TimerManager& manager) {
    m_timerManager = &manager;
}

void ParallaxSystem::setWorldSize(const sf::Vector2f& size) {
    m_worldSize = size;
}

void ParallaxSystem::setClearColor(const sf::Color& color) {
    m_clearColor = color;
}

void ParallaxSystem::setEnabled(bool enabled) {
    m_enabled = enabled;
}

bool ParallaxSystem::isEnabled() const {
    return m_enabled;
}

bool ParallaxSystem::addLayer(const std::string& id, const std::string& textureId,
                               ParallaxLayerType type, int zOrder) {
    if (m_layers.find(id) != m_layers.end()) {
        WIN_LOG_WARNING("Layer already exists: " + id);
        return false;
    }

    if (!m_resourceManager || !m_resourceManager->hasTexture(textureId)) {
        WIN_LOG_ERROR("Texture not found: " + textureId);
        return false;
    }

    sf::Texture& tex = m_resourceManager->getTexture(textureId);
    ParallaxLayer layer(tex);
    layer.id = id;
    layer.textureId = textureId;
    layer.type = type;
    layer.zOrder = zOrder;
    if (type == ParallaxLayerType::Background) layer.scrollSpeed = {0.35f, 0.15f};
    else if (type == ParallaxLayerType::Foreground) layer.scrollSpeed = {1.35f, 1.0f};
    else if (type == ParallaxLayerType::Scrolling) layer.scrollSpeed = {0.25f, 0.1f};

    m_layers.emplace(id, std::move(layer));
    m_renderOrder.push_back(id);

    if (m_autoSort) sortLayers();

    WIN_LOG_INFO("Added parallax layer: " + id);
    return true;
}

bool ParallaxSystem::addLayerFromFile(const std::string& id, const std::string& filePath,
                                       ParallaxLayerType type, int zOrder) {
    if (!m_resourceManager) {
        WIN_LOG_ERROR("ResourceManager not set");
        return false;
    }

    std::string textureId = "parallax_" + id;
    if (!m_resourceManager->hasTexture(textureId)) {
        if (!m_resourceManager->loadTexture(textureId, filePath)) {
            WIN_LOG_ERROR("Failed to load texture: " + filePath);
            return false;
        }
    }

    return addLayer(id, textureId, type, zOrder);
}

void ParallaxSystem::removeLayer(const std::string& id) {
    m_layers.erase(id);
    m_renderOrder.erase(std::remove(m_renderOrder.begin(), m_renderOrder.end(), id),
                        m_renderOrder.end());
}

void ParallaxSystem::clearLayers() {
    m_layers.clear();
    m_renderOrder.clear();
}

bool ParallaxSystem::hasLayer(const std::string& id) const {
    return m_layers.find(id) != m_layers.end();
}

ParallaxLayer& ParallaxSystem::getLayer(const std::string& id) {
    return m_layers.at(id);
}

const ParallaxLayer& ParallaxSystem::getLayerConst(const std::string& id) const {
    return m_layers.at(id);
}

void ParallaxSystem::setLayerPosition(const std::string& id, const sf::Vector2f& position) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.basePosition = position;
        it->second.position = computeLayerWorldPosition(it->second);
    }
}

void ParallaxSystem::setLayerScale(const std::string& id, const sf::Vector2f& scale) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.scale = scale;
        it->second.sprite.setScale(scale);
    }
}

void ParallaxSystem::setLayerRotation(const std::string& id, float rotation) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.rotation = rotation;
        it->second.sprite.setRotation(sf::degrees(rotation));
    }
}

void ParallaxSystem::setLayerColor(const std::string& id, const sf::Color& color) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.color = color;
        sf::Color c = color;
        c.a = static_cast<uint8_t>(std::clamp(it->second.opacity, 0.f, 1.f) * color.a);
        it->second.sprite.setColor(c);
    }
}

void ParallaxSystem::setLayerOpacity(const std::string& id, float opacity) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.opacity = std::clamp(opacity, 0.f, 1.f);
        sf::Color c = it->second.color;
        c.a = static_cast<uint8_t>(it->second.opacity * c.a);
        it->second.sprite.setColor(c);
    }
}

void ParallaxSystem::setLayerZOrder(const std::string& id, int zOrder) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.zOrder = zOrder;
        if (m_autoSort) sortLayers();
    }
}

void ParallaxSystem::setLayerType(const std::string& id, ParallaxLayerType type) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.type = type;
    }
}

void ParallaxSystem::setLayerScrollSpeed(const std::string& id, const sf::Vector2f& speed) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.scrollSpeed = speed;
    }
}

void ParallaxSystem::setLayerAutoScroll(const std::string& id, const sf::Vector2f& speed) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.autoScroll = speed;
    }
}

void ParallaxSystem::setLayerFollowZoom(const std::string& id, bool follow) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.followZoom = follow;
    }
}

void ParallaxSystem::setLayerWave(const std::string& id, const sf::Vector2f& amplitude, const sf::Vector2f& frequency) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.waveAmplitude = amplitude;
        it->second.waveFrequency = frequency;
    }
}

void ParallaxSystem::setLayerLoopMode(const std::string& id, LoopMode mode) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.loopMode = mode;
        if (it->second.autoLoopOffset && it->second.texture) {
            auto size = it->second.texture->getSize();
            it->second.loopOffset = sf::Vector2f(static_cast<float>(size.x),
                                                  static_cast<float>(size.y));
        }
    }
}

void ParallaxSystem::setLayerShader(const std::string& id, sf::Shader& shader) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.shader = &shader;
    }
}

void ParallaxSystem::setLayerBlendMode(const std::string& id, const sf::BlendMode& mode) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.blendMode = mode;
    }
}

void ParallaxSystem::setLayerFadeOnEdges(const std::string& id, bool enable, float distance) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.fadeOnEdges = enable;
        it->second.fadeDistance = std::max(1.f, distance);
    }
}

void ParallaxSystem::setLayerAnimationFrames(const std::string& id,
                                              const std::vector<sf::IntRect>& frames,
                                              float speed) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.animationFrames = frames;
        it->second.animationSpeed = speed;
        it->second.animated = !frames.empty();
        it->second.currentFrame = 0;
        it->second.animationTime = 0.f;

        if (!frames.empty()) {
            it->second.sprite.setTextureRect(frames[0]);
            it->second.sprite.setOrigin({static_cast<float>(frames[0].size.x) * 0.5f,
                                         static_cast<float>(frames[0].size.y) * 0.5f});
        }
    }
}

void ParallaxSystem::setLayerAnimationEnabled(const std::string& id, bool enabled) {
    auto it = m_layers.find(id);
    if (it != m_layers.end() && !it->second.animationFrames.empty()) {
        it->second.animated = enabled;
    }
}

void ParallaxSystem::setLayerAnimationSpeed(const std::string& id, float speed) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.animationSpeed = speed;
    }
}

void ParallaxSystem::setLayerUpdateCallback(const std::string& id,
                                             std::function<void(ParallaxLayer&, float)> callback) {
    auto it = m_layers.find(id);
    if (it != m_layers.end()) {
        it->second.onUpdate = std::move(callback);
    }
}

// =========================================================
// CALCUL PARALLAX EXACT SANS DÉRIVE
// =========================================================
// Convention intuitive :
// - Fixed      : suit la caméra (1:1 avec l'écran)
// - Static     : ancré dans le monde (0 suivie de caméra)
// - Background : scrollSpeed = 0.0 (très lointain) .. 1.0 (plan normal)
// - Parallax   : scrollSpeed = facteur de vitesse visuelle (0 = fixe écran, 1 = monde)
// - Foreground : scrollSpeed > 1.0 (défile plus vite que le monde)
sf::Vector2f ParallaxSystem::computeLayerWorldPosition(const ParallaxLayer& layer) const {
    sf::Vector2f camFactor{0.f, 0.f};

    switch (layer.type) {
        case ParallaxLayerType::Static:
            camFactor = {0.f, 0.f};
            break;
        case ParallaxLayerType::Fixed:
            camFactor = {1.f, 1.f};
            break;
        case ParallaxLayerType::Background:
        case ParallaxLayerType::Scrolling:
        case ParallaxLayerType::Parallax:
        case ParallaxLayerType::Foreground:
        default:
            camFactor = {1.f - layer.scrollSpeed.x, 1.f - layer.scrollSpeed.y};
            break;
    }

    sf::Vector2f wave{0.f, 0.f};
    if (layer.waveAmplitude.x != 0.f && layer.waveFrequency.x != 0.f) {
        wave.x = std::sin(layer.waveTime * layer.waveFrequency.x * 2.f * 3.14159265f) * layer.waveAmplitude.x;
    }
    if (layer.waveAmplitude.y != 0.f && layer.waveFrequency.y != 0.f) {
        wave.y = std::cos(layer.waveTime * layer.waveFrequency.y * 2.f * 3.14159265f) * layer.waveAmplitude.y;
    }

    return {
        layer.basePosition.x + layer.autoOffset.x + m_cameraPosition.x * camFactor.x + wave.x,
        layer.basePosition.y + layer.autoOffset.y + m_cameraPosition.y * camFactor.y + wave.y
    };
}

void ParallaxSystem::updateLayerPosition(ParallaxLayer& layer, float dt) {
    layer.autoOffset.x += layer.autoScroll.x * dt;
    layer.autoOffset.y += layer.autoScroll.y * dt;
    layer.waveTime += dt;

    // Modulo propre sur autoOffset pour éviter toute perte de précision float sur de longues sessions
    if (layer.loopMode != LoopMode::None && layer.texture) {
        float periodX = (layer.autoLoopOffset ? static_cast<float>(layer.texture->getSize().x) * std::abs(layer.scale.x) : layer.loopOffset.x);
        float periodY = (layer.autoLoopOffset ? static_cast<float>(layer.texture->getSize().y) * std::abs(layer.scale.y) : layer.loopOffset.y);
        if ((layer.loopMode == LoopMode::Horizontal || layer.loopMode == LoopMode::Both) && periodX > 1.f) {
            layer.autoOffset.x = std::fmod(layer.autoOffset.x, periodX);
        }
        if ((layer.loopMode == LoopMode::Vertical || layer.loopMode == LoopMode::Both) && periodY > 1.f) {
            layer.autoOffset.y = std::fmod(layer.autoOffset.y, periodY);
        }
    }

    layer.position = computeLayerWorldPosition(layer);
}

void ParallaxSystem::updateLayerAnimation(ParallaxLayer& layer, float dt) {
    if (!layer.animated || layer.animationFrames.empty()) return;

    layer.animationTime += dt * layer.animationSpeed;
    constexpr float frameDuration = 1.f / 12.f;

    while (layer.animationTime >= frameDuration) {
        layer.animationTime -= frameDuration;
        layer.currentFrame = (layer.currentFrame + 1) % static_cast<int>(layer.animationFrames.size());
        layer.sprite.setTextureRect(layer.animationFrames[layer.currentFrame]);
    }
}

bool ParallaxSystem::isLayerVisible(const ParallaxLayer& layer, const sf::View& view) const {
    if (layer.loopMode != LoopMode::None || layer.type == ParallaxLayerType::Fixed) return true;

    sf::Vector2f viewCenter = view.getCenter();
    sf::Vector2f viewSize = view.getSize();
    sf::Vector2f viewMin = viewCenter - viewSize * 0.5f;
    sf::Vector2f viewMax = viewCenter + viewSize * 0.5f;

    float halfWidth = (static_cast<float>(layer.originalSize.x) * std::abs(layer.scale.x)) * 0.5f;
    float halfHeight = (static_cast<float>(layer.originalSize.y) * std::abs(layer.scale.y)) * 0.5f;

    return !(layer.position.x + halfWidth < viewMin.x || layer.position.x - halfWidth > viewMax.x ||
             layer.position.y + halfHeight < viewMin.y || layer.position.y - halfHeight > viewMax.y);
}

void ParallaxSystem::updateLayerOpacity(ParallaxLayer& layer, const sf::View& view) {
    float alpha = 1.f;
    if (layer.fadeOnEdges) {
        sf::Vector2f viewCenter = view.getCenter();
        sf::Vector2f viewSize = view.getSize();
        float distX = std::abs(layer.position.x - viewCenter.x);
        float distY = std::abs(layer.position.y - viewCenter.y);
        float fadeD = std::max(1.f, layer.fadeDistance);

        if (distX > viewSize.x * 0.5f) {
            alpha *= 1.f - (distX - viewSize.x * 0.5f) / fadeD;
        }
        if (distY > viewSize.y * 0.5f) {
            alpha *= 1.f - (distY - viewSize.y * 0.5f) / fadeD;
        }
        alpha = std::clamp(alpha, 0.f, 1.f);
    }

    sf::Color color = layer.color;
    color.a = static_cast<uint8_t>(alpha * std::clamp(layer.opacity, 0.f, 1.f) * static_cast<float>(layer.color.a));
    layer.sprite.setColor(color);
}

void ParallaxSystem::sortLayers() {
    std::sort(m_renderOrder.begin(), m_renderOrder.end(),
        [this](const std::string& a, const std::string& b) {
            return m_layers[a].zOrder < m_layers[b].zOrder;
        });
}

void ParallaxSystem::update(float dt) {
    if (!m_enabled) return;

    auto startTime = std::chrono::steady_clock::now();

    if (m_camera) {
        m_cameraPosition = m_camera->getPosition();
        m_cameraZoom = std::max(0.05f, m_camera->getZoom());
    }

    for (auto& pair : m_layers) {
        auto& layer = pair.second;

        updateLayerPosition(layer, dt);
        updateLayerAnimation(layer, dt);

        layer.sprite.setPosition(layer.position);
        sf::Vector2f finalScale = layer.scale;
        if (layer.type == ParallaxLayerType::Fixed && layer.followZoom) {
            finalScale.x *= m_cameraZoom;
            finalScale.y *= m_cameraZoom;
        }
        layer.sprite.setScale(finalScale);
        layer.sprite.setRotation(sf::degrees(layer.rotation));

        if (layer.onUpdate) {
            layer.onUpdate(layer, dt);
        }
    }

    auto endTime = std::chrono::steady_clock::now();
    m_stats.updateTime = std::chrono::duration<float>(endTime - startTime).count();
    m_stats.layerCount = static_cast<int>(m_layers.size());
}

void ParallaxSystem::renderLayer(sf::RenderWindow& window, const std::string& id) {
    if (!m_enabled) return;
    auto it = m_layers.find(id);
    if (it == m_layers.end()) return;

    auto& layer = it->second;
    sf::View currentView = window.getView();
    if (!isLayerVisible(layer, currentView)) return;

    updateLayerOpacity(layer, currentView);
    if (layer.opacity <= 0.f) return;

    sf::RenderStates states;
    states.blendMode = layer.blendMode;
    states.shader = layer.shader;

    sf::Vector2f tileSize = layer.loopOffset;
    if (layer.autoLoopOffset && layer.texture) {
        tileSize.x = static_cast<float>(layer.texture->getSize().x) * std::abs(layer.scale.x);
        tileSize.y = static_cast<float>(layer.texture->getSize().y) * std::abs(layer.scale.y);
    }

    bool hasHScroll = (layer.loopMode == LoopMode::Horizontal || layer.loopMode == LoopMode::Both) && tileSize.x > 1.f;
    bool hasVScroll = (layer.loopMode == LoopMode::Vertical   || layer.loopMode == LoopMode::Both) && tileSize.y > 1.f;

    if (!hasHScroll && !hasVScroll) {
        window.draw(layer.sprite, states);
        return;
    }

    sf::Vector2f viewCenter = currentView.getCenter();
    sf::Vector2f viewSize = currentView.getSize();
    float viewLeft   = viewCenter.x - viewSize.x * 0.5f;
    float viewRight  = viewCenter.x + viewSize.x * 0.5f;
    float viewTop    = viewCenter.y - viewSize.y * 0.5f;
    float viewBottom = viewCenter.y + viewSize.y * 0.5f;

    int minCol = 0, maxCol = 0;
    if (hasHScroll) {
        minCol = static_cast<int>(std::floor((viewLeft - layer.position.x) / tileSize.x)) - 1;
        maxCol = static_cast<int>(std::ceil((viewRight - layer.position.x) / tileSize.x)) + 1;
    }
    int minRow = 0, maxRow = 0;
    if (hasVScroll) {
        minRow = static_cast<int>(std::floor((viewTop - layer.position.y) / tileSize.y)) - 1;
        maxRow = static_cast<int>(std::ceil((viewBottom - layer.position.y) / tileSize.y)) + 1;
    }

    sf::Sprite tile = layer.sprite;
    for (int r = minRow; r <= maxRow; ++r) {
        for (int c = minCol; c <= maxCol; ++c) {
            tile.setPosition({layer.position.x + c * tileSize.x,
                              layer.position.y + r * tileSize.y});
            window.draw(tile, states);
        }
    }
}

void ParallaxSystem::render(sf::RenderWindow& window) {
    if (!m_enabled) return;

    auto startTime = std::chrono::steady_clock::now();
    m_stats.visibleLayers = 0;
    sf::View currentView = window.getView();

    for (const auto& id : m_renderOrder) {
        auto it = m_layers.find(id);
        if (it == m_layers.end()) continue;
        if (it->second.opacity <= 0.f) continue;
        if (!isLayerVisible(it->second, currentView)) continue;
        m_stats.visibleLayers++;
        renderLayer(window, id);
    }

    auto endTime = std::chrono::steady_clock::now();
    m_stats.renderTime = std::chrono::duration<float>(endTime - startTime).count();
}

void ParallaxSystem::reset() {
    clearLayers();
    m_cameraPosition = {0.f, 0.f};
    m_cameraZoom = 1.f;
}

void ParallaxSystem::setRenderOrder(const std::vector<std::string>& order) {
    m_renderOrder = order;
    m_autoSort = false;
}

std::vector<std::string> ParallaxSystem::getRenderOrder() const {
    return m_renderOrder;
}

nlohmann::json ParallaxSystem::toJson() const {
    nlohmann::json j;
    for (const auto& pair : m_layers) {
        const auto& layer = pair.second;
        nlohmann::json layerJson;
        layerJson["id"] = layer.id;
        layerJson["textureId"] = layer.textureId;
        layerJson["position"] = {{"x", layer.basePosition.x}, {"y", layer.basePosition.y}};
        layerJson["scale"] = {{"x", layer.scale.x}, {"y", layer.scale.y}};
        layerJson["rotation"] = layer.rotation;
        layerJson["opacity"] = layer.opacity;
        layerJson["zOrder"] = layer.zOrder;
        layerJson["type"] = static_cast<int>(layer.type);
        layerJson["scrollSpeed"] = {{"x", layer.scrollSpeed.x}, {"y", layer.scrollSpeed.y}};
        layerJson["autoScroll"] = {{"x", layer.autoScroll.x}, {"y", layer.autoScroll.y}};
        layerJson["loopMode"] = static_cast<int>(layer.loopMode);
        j["layers"][layer.id] = layerJson;
    }
    j["renderOrder"] = m_renderOrder;
    j["worldSize"] = {{"x", m_worldSize.x}, {"y", m_worldSize.y}};
    return j;
}

bool ParallaxSystem::fromJson(const nlohmann::json& j) {
    try {
        clearLayers();
        if (j.contains("layers")) {
            for (const auto& [id, layerJson] : j["layers"].items()) {
                std::string textureId = layerJson.value("textureId", "");
                if (!m_resourceManager || !m_resourceManager->hasTexture(textureId)) continue;

                ParallaxLayerType type = static_cast<ParallaxLayerType>(
                    layerJson.value("type", static_cast<int>(ParallaxLayerType::Parallax)));
                int zOrder = layerJson.value("zOrder", 0);

                if (addLayer(id, textureId, type, zOrder)) {
                    auto& layer = getLayer(id);
                    if (layerJson.contains("position")) {
                        setLayerPosition(id, {layerJson["position"].value("x", 0.f),
                                              layerJson["position"].value("y", 0.f)});
                    }
                    if (layerJson.contains("scale")) {
                        setLayerScale(id, {layerJson["scale"].value("x", 1.f),
                                           layerJson["scale"].value("y", 1.f)});
                    }
                    setLayerRotation(id, layerJson.value("rotation", 0.f));
                    setLayerOpacity(id, layerJson.value("opacity", 1.f));
                    if (layerJson.contains("scrollSpeed")) {
                        layer.scrollSpeed.x = layerJson["scrollSpeed"].value("x", 0.5f);
                        layer.scrollSpeed.y = layerJson["scrollSpeed"].value("y", 0.5f);
                    }
                    if (layerJson.contains("autoScroll")) {
                        layer.autoScroll.x = layerJson["autoScroll"].value("x", 0.f);
                        layer.autoScroll.y = layerJson["autoScroll"].value("y", 0.f);
                    }
                    setLayerLoopMode(id, static_cast<LoopMode>(
                        layerJson.value("loopMode", static_cast<int>(LoopMode::None))));
                }
            }
        }

        if (j.contains("renderOrder")) {
            m_renderOrder = j["renderOrder"].get<std::vector<std::string>>();
            m_autoSort = false;
        }
        if (j.contains("worldSize")) {
            m_worldSize.x = j["worldSize"].value("x", 0.f);
            m_worldSize.y = j["worldSize"].value("y", 0.f);
        }
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load parallax config: " + std::string(e.what()));
        return false;
    }
}

bool ParallaxSystem::saveToFile(const std::string& filePath) const {
    try {
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save parallax config: " + std::string(e.what()));
        return false;
    }
}

bool ParallaxSystem::loadFromFile(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return fromJson(j);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load parallax config: " + std::string(e.what()));
        return false;
    }
}

void ParallaxSystem::printStats() const {
    WIN_LOG_INFO("=== ParallaxSystem Stats ===");
    WIN_LOG_INFO("Total layers: " + std::to_string(m_stats.layerCount));
    WIN_LOG_INFO("Visible layers: " + std::to_string(m_stats.visibleLayers));
    WIN_LOG_INFO("Update time: " + std::to_string(m_stats.updateTime * 1000.f) + "ms");
    WIN_LOG_INFO("Render time: " + std::to_string(m_stats.renderTime * 1000.f) + "ms");
    WIN_LOG_INFO("Enabled: " + std::string(m_enabled ? "Yes" : "No"));
    WIN_LOG_INFO("===========================");
}

void ParallaxSystem::addBackground(const std::string& id, const std::string& textureId,
                                    const sf::Vector2f& scrollSpeed) {
    if (addLayer(id, textureId, ParallaxLayerType::Background, -100)) {
        setLayerScrollSpeed(id, scrollSpeed);
    }
}

void ParallaxSystem::addForeground(const std::string& id, const std::string& textureId,
                                    const sf::Vector2f& scrollSpeed) {
    if (addLayer(id, textureId, ParallaxLayerType::Foreground, 100)) {
        setLayerScrollSpeed(id, scrollSpeed);
    }
}

void ParallaxSystem::addScrollingBackground(const std::string& id, const std::string& textureId,
                                             const sf::Vector2f& autoScroll) {
    if (addLayer(id, textureId, ParallaxLayerType::Scrolling, -50)) {
        setLayerAutoScroll(id, autoScroll);
        setLayerLoopMode(id, LoopMode::Horizontal);
    }
}

} // namespace Effects
} // namespace win