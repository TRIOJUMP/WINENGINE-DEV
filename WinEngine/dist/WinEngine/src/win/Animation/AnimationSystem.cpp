// win/Animation/AnimationSystem.cpp
#include <win/Animation/AnimationSystem.hpp>
#include <win/Utils/Logger.hpp>
#include <win/Utils/Utilities.hpp>
#include <fstream>
#include <cmath>
#include <queue>
#include <algorithm>
#include <chrono>
#include <thread>

namespace win {

namespace {
constexpr float kPi = 3.14159265358979f;
inline float fpsToTime(float fps) { return fps > 0.0001f ? 1.f / fps : 0.1f; }

// Trie les rectangles par lignes (centre vertical proche = meme ligne) puis de gauche a droite
void sortRowsThenX(std::vector<sf::IntRect>& rects) {
    std::sort(rects.begin(), rects.end(), [](const sf::IntRect& a, const sf::IntRect& b) {
        return a.position.y + a.size.y * 0.5f < b.position.y + b.size.y * 0.5f;
    });
    size_t i = 0;
    while (i < rects.size()) {
        const float rowCenter = rects[i].position.y + rects[i].size.y * 0.5f;
        const float tol = std::max(1, rects[i].size.y) * 0.5f;
        size_t j = i + 1;
        while (j < rects.size() && std::abs(rects[j].position.y + rects[j].size.y * 0.5f - rowCenter) <= tol) ++j;
        std::sort(rects.begin() + i, rects.begin() + j, [](const sf::IntRect& a, const sf::IntRect& b) {
            return a.position.x < b.position.x;
        });
        i = j;
    }
}

// Animation "spritesheet decoupee" : UNE texture partagee + un rectangle par frame (au lieu d'une texture par frame)
Animation makeCutterAnimation(const std::string& name, const sf::Texture& source,
                              const std::vector<SpriteFrame>& frames, int start, int end, float fps) {
    Animation anim;
    anim.name = name;
    anim.type = AnimationType::Spritesheet;
    if (frames.empty()) return anim;
    start = std::clamp(start, 0, (int)frames.size() - 1);
    end = std::clamp(end, start, (int)frames.size() - 1);
    anim.texture = std::make_shared<sf::Texture>(source);
    for (int i = start; i <= end; ++i) anim.frameRects.push_back(frames[i].rect);
    anim.frameCount = (int)anim.frameRects.size();
    anim.frameWidth = anim.frameRects.front().size.x;
    anim.frameHeight = anim.frameRects.front().size.y;
    anim.frameTime = fpsToTime(fps);
    anim.repeat = true;
    anim.speed = 1.f;
    return anim;
}
} // namespace

// =========================================================
// SPRITESHEET CUTTER - IMPL�MENTATIONS
// =========================================================

bool SpriteSheetCutter::loadFromFile(const std::string& filePath) {
    if (!m_texture.loadFromFile(filePath)) {
        WIN_LOG_ERROR("Failed to load texture: " + filePath);
        return false;
    }
    return true;
}

bool SpriteSheetCutter::loadFromTexture(const sf::Texture& texture) {
    m_texture = texture;
    return true;
}

void SpriteSheetCutter::setConfig(const SpriteSheetCutterConfig& config) {
    m_config = config;
}

const SpriteSheetCutterConfig& SpriteSheetCutter::getConfig() const {
    return m_config;
}

bool SpriteSheetCutter::isPixelSolid(const sf::Image& image, int x, int y) {
    if (x < 0 || x >= (int)image.getSize().x || y < 0 || y >= (int)image.getSize().y) {
        return false;
    }
    sf::Color pixel = image.getPixel({(unsigned int)x, (unsigned int)y});
    return pixel.a > m_config.alphaThreshold;
}

bool SpriteSheetCutter::isPixelCutColor(const sf::Image& image, int x, int y) {
    if (x < 0 || x >= (int)image.getSize().x || y < 0 || y >= (int)image.getSize().y) {
        return false;
    }
    sf::Color pixel = image.getPixel({(unsigned int)x, (unsigned int)y});
    return std::abs(pixel.r - m_config.cutColor.r) <= m_config.tolerance &&
           std::abs(pixel.g - m_config.cutColor.g) <= m_config.tolerance &&
           std::abs(pixel.b - m_config.cutColor.b) <= m_config.tolerance;
}

sf::IntRect SpriteSheetCutter::findFrameBounds(int startX, int startY, std::vector<std::vector<bool>>& visited) {
    sf::Image image = m_texture.copyToImage();
    return findFrameBounds(image, startX, startY, visited);
}

sf::IntRect SpriteSheetCutter::findFrameBounds(const sf::Image& image, int startX, int startY, std::vector<std::vector<bool>>& visited) {
    int width = (int)image.getSize().x;
    int height = (int)image.getSize().y;

    int minX = startX, maxX = startX;
    int minY = startY, maxY = startY;

    std::queue<std::pair<int,int>> queue;
    visited[startY][startX] = true;
    queue.push({startX, startY});

    while (!queue.empty()) {
        auto [x, y] = queue.front();
        queue.pop();

        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);

        int dx[] = {1, -1, 0, 0};
        int dy[] = {0, 0, 1, -1};

        for (int i = 0; i < 4; ++i) {
            int nx = x + dx[i];
            int ny = y + dy[i];
            if (nx >= 0 && nx < width && ny >= 0 && ny < height && !visited[ny][nx]) {
                sf::Color pixel = image.getPixel({(unsigned int)nx, (unsigned int)ny});
                if (pixel.a > m_config.alphaThreshold) {
                    visited[ny][nx] = true;
                    queue.push({nx, ny});
                }
            }
        }
    }

    return sf::IntRect({minX, minY}, {maxX - minX + 1, maxY - minY + 1});
}

std::vector<sf::IntRect> SpriteSheetCutter::detectGrid() {
    std::vector<sf::IntRect> rects;
    const int texW = (int)m_texture.getSize().x;
    const int texH = (int)m_texture.getSize().y;
    if (texW <= 0 || texH <= 0) return rects;   // avant : division par zero si la texture n'etait pas chargee

    int frameW = m_config.frameWidth;
    int frameH = m_config.frameHeight;
    if (frameW <= 0) frameW = texW / std::max(1, m_config.cols);
    if (frameH <= 0) frameH = texH / std::max(1, m_config.rows);
    if (frameW <= 0 || frameH <= 0) return rects;

    // Nombre de colonnes/lignes : on tient compte du decalage, du padding et de la marge
    int cols = m_config.cols > 0 ? m_config.cols
             : std::max(0, (texW - m_config.offsetX - m_config.padding + m_config.margin) / (frameW + m_config.margin));
    int rows = m_config.rows > 0 ? m_config.rows
             : std::max(0, (texH - m_config.offsetY - m_config.padding + m_config.margin) / (frameH + m_config.margin));

    if (m_config.cols > 0 && cols > 0) {
        const int usableWidth = texW - m_config.offsetX - m_config.padding -
            std::max(0, cols - 1) * m_config.margin;
        if (usableWidth >= cols) {
            frameW = std::min(frameW, usableWidth / cols);
        }
    }
    if (m_config.rows > 0 && rows > 0) {
        const int usableHeight = texH - m_config.offsetY - m_config.padding -
            std::max(0, rows - 1) * m_config.margin;
        if (usableHeight >= rows) {
            frameH = std::min(frameH, usableHeight / rows);
        }
    }

    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < cols; ++col) {
            int x = m_config.offsetX + col * (frameW + m_config.margin) + m_config.padding;
            int y = m_config.offsetY + row * (frameH + m_config.margin) + m_config.padding;
            if (x >= 0 && y >= 0 && x + frameW <= texW && y + frameH <= texH) {
                rects.push_back(sf::IntRect({x, y}, {frameW, frameH}));
            }
        }
    }
    return rects;
}

std::vector<sf::IntRect> SpriteSheetCutter::detectRowByRow() {
    std::vector<sf::IntRect> rects;
    sf::Image image = m_texture.copyToImage();
    int width = image.getSize().x;
    int height = image.getSize().y;

    int currentX = m_config.offsetX;
    int currentY = m_config.offsetY;
    int frameH = m_config.frameHeight;

    if (frameH <= 0) frameH = 32;

    while (currentY + frameH <= height) {
        int frameW = m_config.frameWidth;

        if (frameW <= 0) {
            frameW = width - currentX;
            for (int x = currentX; x < width; ++x) {
                bool hasContent = false;
                for (int y = currentY; y < currentY + frameH; ++y) {
                    if (isPixelSolid(image, x, y)) {
                        hasContent = true;
                        break;
                    }
                }
                if (!hasContent) {
                    frameW = x - currentX;
                    break;
                }
            }
            if (frameW <= 0) frameW = 32;
        }

        rects.push_back(sf::IntRect({currentX, currentY}, {frameW, frameH}));
        currentX += frameW + m_config.margin;

        if (currentX + frameW > width) {
            currentY += frameH + m_config.margin;
            currentX = m_config.offsetX;
        }
    }

    return rects;
}

std::vector<sf::IntRect> SpriteSheetCutter::detectColumnByColumn() {
    std::vector<sf::IntRect> rects;
    sf::Image image = m_texture.copyToImage();
    int width = image.getSize().x;
    int height = image.getSize().y;

    int currentX = m_config.offsetX;
    int currentY = m_config.offsetY;
    int frameW = m_config.frameWidth;

    if (frameW <= 0) frameW = 32;

    while (currentX + frameW <= width) {
        int frameH = m_config.frameHeight;

        if (frameH <= 0) {
            frameH = height - currentY;
            for (int y = currentY; y < height; ++y) {
                bool hasContent = false;
                for (int x = currentX; x < currentX + frameW; ++x) {
                    if (isPixelSolid(image, x, y)) {
                        hasContent = true;
                        break;
                    }
                }
                if (!hasContent) {
                    frameH = y - currentY;
                    break;
                }
            }
            if (frameH <= 0) frameH = 32;
        }

        rects.push_back(sf::IntRect({currentX, currentY}, {frameW, frameH}));
        currentY += frameH + m_config.margin;

        if (currentY + frameH > height) {
            currentX += frameW + m_config.margin;
            currentY = m_config.offsetY;
        }
    }

    return rects;
}

std::vector<sf::IntRect> SpriteSheetCutter::detectFree() {
    std::vector<sf::IntRect> rects;
    sf::Image image = m_texture.copyToImage();
    int width = image.getSize().x;
    int height = image.getSize().y;

    std::vector<std::vector<bool>> used(height, std::vector<bool>(width, false));

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!used[y][x] && isPixelSolid(image, x, y)) {
                int frameW = 1, frameH = 1;

                while (x + frameW < width && !used[y][x + frameW] && isPixelSolid(image, x + frameW, y)) {
                    bool solidRow = true;
                    for (int ky = 0; ky < frameH && solidRow; ++ky) {
                        if (y + ky < height && !isPixelSolid(image, x + frameW, y + ky)) {
                            solidRow = false;
                        }
                    }
                    if (solidRow) frameW++;
                    else break;
                }

                while (y + frameH < height && !used[y + frameH][x] && isPixelSolid(image, x, y + frameH)) {
                    bool solidCol = true;
                    for (int kx = 0; kx < frameW && solidCol; ++kx) {
                        if (x + kx < width && !isPixelSolid(image, x + kx, y + frameH)) {
                            solidCol = false;
                        }
                    }
                    if (solidCol) frameH++;
                    else break;
                }

                for (int fy = 0; fy < frameH; ++fy) {
                    for (int fx = 0; fx < frameW; ++fx) {
                        if (y + fy < height && x + fx < width) {
                            used[y + fy][x + fx] = true;
                        }
                    }
                }

                if (frameW >= m_config.minFrameSize && frameH >= m_config.minFrameSize) {
                    rects.push_back(sf::IntRect({x, y}, {frameW, frameH}));
                }
            }
        }
    }

    return rects;
}

std::vector<sf::IntRect> SpriteSheetCutter::detectByColor() {
    // cutColor = couleur de FOND (ex. magenta) : les sprites sont les zones connexes de pixels
    // differents de cette couleur et non transparents. (Avant : la detection partait des pixels de la couleur
    // de coupe puis suivait la transparence, ce qui ne donnait rien d'utile.)
    std::vector<sf::IntRect> rects;
    sf::Image image = m_texture.copyToImage();
    const int width = (int)image.getSize().x;
    const int height = (int)image.getSize().y;
    if (width <= 0 || height <= 0) return rects;

    std::vector<char> visited((size_t)width * height, 0);
    auto isSprite = [&](int x, int y) {
        return !isPixelCutColor(image, x, y) && image.getPixel({(unsigned)x, (unsigned)y}).a > m_config.alphaThreshold;
    };

    std::vector<std::pair<int,int>> stack;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (visited[(size_t)y * width + x] || !isSprite(x, y)) continue;
            int minX = x, maxX = x, minY = y, maxY = y;
            visited[(size_t)y * width + x] = 1;
            stack.clear();
            stack.push_back({x, y});
            while (!stack.empty()) {
                auto [cx, cy] = stack.back();
                stack.pop_back();
                minX = std::min(minX, cx); maxX = std::max(maxX, cx);
                minY = std::min(minY, cy); maxY = std::max(maxY, cy);
                static const int dx[4] = {1, -1, 0, 0};
                static const int dy[4] = {0, 0, 1, -1};
                for (int k = 0; k < 4; ++k) {
                    int nx = cx + dx[k], ny = cy + dy[k];
                    if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                    size_t idx = (size_t)ny * width + nx;
                    if (visited[idx] || !isSprite(nx, ny)) continue;
                    visited[idx] = 1;
                    stack.push_back({nx, ny});
                }
            }
            sf::IntRect bounds({minX, minY}, {maxX - minX + 1, maxY - minY + 1});
            if (bounds.size.x >= m_config.minFrameSize && bounds.size.y >= m_config.minFrameSize) rects.push_back(bounds);
        }
    }
    return rects;
}

std::vector<sf::IntRect> SpriteSheetCutter::detectByAlpha() {
    // Avant : balayage par lignes qui creait un rectangle par ligne de pixels (doublons et rectangles
    // qui se chevauchent). Les zones connexes donnent un rectangle par sprite.
    return detectConnectedComponents();
}

std::vector<sf::IntRect> SpriteSheetCutter::detectConnectedComponents() {
    std::vector<sf::IntRect> rects;
    sf::Image image = m_texture.copyToImage();
    int width = (int)image.getSize().x;
    int height = (int)image.getSize().y;
    if (width <= 0 || height <= 0) return rects;

    std::vector<std::vector<bool>> visited(height, std::vector<bool>(width, false));

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (visited[y][x]) continue;
            sf::Color pixel = image.getPixel({(unsigned int)x, (unsigned int)y});
            if (pixel.a > m_config.alphaThreshold && !visited[y][x]) {
                sf::IntRect bounds = findFrameBounds(image, x, y, visited);
                if (bounds.size.x >= m_config.minFrameSize && bounds.size.y >= m_config.minFrameSize) {
                    rects.push_back(bounds);
                }
            }
        }
    }

    if (m_config.sortByPosition) sortRowsThenX(rects);   // avant : tri par y strict (lignes melangees)

    return rects;
}

void SpriteSheetCutter::cut() {
    m_frames.clear();
    if (m_texture.getSize().x == 0 || m_texture.getSize().y == 0) {
        WIN_LOG_ERROR("SpriteSheetCutter::cut : texture vide ou non chargee");
        return;
    }

    std::vector<sf::IntRect> rects;
    bool gridLike = false;   // modes ou les cases sont fixes et peuvent etre vides

    if (m_config.autoDetectByColor) {
        rects = detectByColor();   // avant : jamais atteint, car le mode Grid donnait presque toujours des cases
    } else {
        switch (m_config.mode) {
            case SpriteSheetCutterConfig::CutMode::Grid:                rects = detectGrid(); gridLike = true; break;
            case SpriteSheetCutterConfig::CutMode::RowByRow:            rects = detectRowByRow(); gridLike = true; break;
            case SpriteSheetCutterConfig::CutMode::ColumnByColumn:      rects = detectColumnByColumn(); gridLike = true; break;
            case SpriteSheetCutterConfig::CutMode::Free:                rects = detectFree(); break;
            case SpriteSheetCutterConfig::CutMode::ConnectedComponents: rects = detectConnectedComponents(); break;
        }
    }
    if (m_config.autoDetectByAlpha && rects.empty()) {
        rects = detectByAlpha();
        gridLike = false;
    }

    // removeEmptyFrames : ignore les cases entierement transparentes (avant : option sans effet)
    if (gridLike && m_config.removeEmptyFrames) {
        sf::Image image = m_texture.copyToImage();
        std::vector<sf::IntRect> kept;
        for (const auto& r : rects) {
            bool solid = false;
            for (int y = r.position.y; y < r.position.y + r.size.y && !solid; ++y)
                for (int x = r.position.x; x < r.position.x + r.size.x; ++x)
                    if (isPixelSolid(image, x, y)) { solid = true; break; }
            if (solid) kept.push_back(r);
        }
        rects.swap(kept);
    }
    if (!gridLike) {
        rects.erase(std::remove_if(rects.begin(), rects.end(), [&](const sf::IntRect& r) {
            return r.size.x < m_config.minFrameSize || r.size.y < m_config.minFrameSize;
        }), rects.end());
        if (m_config.sortByPosition) sortRowsThenX(rects);
    }

    for (size_t i = 0; i < rects.size(); ++i) {
        SpriteFrame frame;
        frame.rect = rects[i];
        frame.index = (int)i;
        frame.name = "frame_" + std::to_string(i);
        m_frames.push_back(frame);
    }
}

std::vector<sf::IntRect> SpriteSheetCutter::getFrameRects() const {
    std::vector<sf::IntRect> rects;
    for (const auto& frame : m_frames) {
        rects.push_back(frame.rect);
    }
    return rects;
}

void SpriteSheetCutter::exportToJson(const std::string& filePath) {
    nlohmann::json j;
    j["imagePath"] = "";
    j["frameWidth"] = m_config.frameWidth;
    j["frameHeight"] = m_config.frameHeight;

    for (const auto& frame : m_frames) {
        nlohmann::json f;
        f["x"] = frame.rect.position.x;
        f["y"] = frame.rect.position.y;
        f["w"] = frame.rect.size.x;
        f["h"] = frame.rect.size.y;
        f["name"] = frame.name;
        f["index"] = frame.index;
        j["frames"].push_back(f);
    }

    std::ofstream file(filePath);
    if (file.is_open()) {
        file << j.dump(4);
    }
}

bool SpriteSheetCutter::importFromJson(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) return false;

    nlohmann::json j;
    try {
        file >> j;
        if (!j.is_object() || !j.contains("frames") || !j["frames"].is_array()) return false;

        std::vector<SpriteFrame> frames;
        frames.reserve(j["frames"].size());
        for (const auto& f : j["frames"]) {
            if (!f.is_object()) return false;
            SpriteFrame frame;
            frame.rect = sf::IntRect(
                {f.value("x", 0), f.value("y", 0)},
                {f.value("w", 0), f.value("h", 0)}
            );
            frame.name = f.value("name", "");
            frame.index = f.value("index", 0);
            frames.push_back(std::move(frame));
        }
        m_frames = std::move(frames);
    } catch (const nlohmann::json::exception&) {
        return false;
    }

    return true;
}

void SpriteSheetCutter::generateAnimation(AnimationSystem& animSystem, const std::string& animName, float fps) {
    if (m_frames.empty()) {
        WIN_LOG_WARNING("SpriteSheetCutter::generateAnimation : aucune frame (appeler cut() d'abord)");
        return;
    }
    animSystem.addAnimation(makeCutterAnimation(animName, m_texture, m_frames, 0, (int)m_frames.size() - 1, fps));
}

// =========================================================
// SPRITESHEET CUTTER CONFIG - JSON/INI
// =========================================================

nlohmann::json SpriteSheetCutterConfig::toJson() const {
    nlohmann::json j;
    j["frameWidth"] = frameWidth;
    j["frameHeight"] = frameHeight;
    j["rows"] = rows;
    j["cols"] = cols;
    j["margin"] = margin;
    j["padding"] = padding;
    j["offsetX"] = offsetX;
    j["offsetY"] = offsetY;
    j["autoDetectByAlpha"] = autoDetectByAlpha;
    j["alphaThreshold"] = alphaThreshold;
    j["removeEmptyFrames"] = removeEmptyFrames;
    j["minFrameSize"] = minFrameSize;
    j["mode"] = static_cast<int>(mode);
    return j;
}

void SpriteSheetCutterConfig::fromJson(const nlohmann::json& j) {
    frameWidth = j.value("frameWidth", 0);
    frameHeight = j.value("frameHeight", 0);
    rows = j.value("rows", 0);
    cols = j.value("cols", 0);
    margin = j.value("margin", 0);
    padding = j.value("padding", 0);
    offsetX = j.value("offsetX", 0);
    offsetY = j.value("offsetY", 0);
    autoDetectByAlpha = j.value("autoDetectByAlpha", true);
    alphaThreshold = j.value("alphaThreshold", 10);
    removeEmptyFrames = j.value("removeEmptyFrames", true);
    minFrameSize = j.value("minFrameSize", 4);
    mode = static_cast<CutMode>(j.value("mode", 0));
}

// =========================================================
// SPRITE FRAME - JSON
// =========================================================

nlohmann::json SpriteFrame::toJson() const {
    nlohmann::json j;
    j["x"] = rect.position.x;
    j["y"] = rect.position.y;
    j["w"] = rect.size.x;
    j["h"] = rect.size.y;
    j["name"] = name;
    j["index"] = index;
    j["row"] = row;
    j["col"] = col;
    j["duration"] = duration;
    return j;
}

void SpriteFrame::fromJson(const nlohmann::json& j) {
    rect = sf::IntRect({j.value("x", 0), j.value("y", 0)}, {j.value("w", 0), j.value("h", 0)});
    name = j.value("name", "");
    index = j.value("index", 0);
    row = j.value("row", 0);
    col = j.value("col", 0);
    duration = j.value("duration", 0.f);
}

// =========================================================
// SQUASH & STRETCH CONFIG - JSON/INI
// =========================================================

nlohmann::json SquashStretchConfig::toJson() const {
    nlohmann::json j;
    j["enabled"] = enabled;
    j["squashFactor"] = squashFactor;
    j["stretchFactor"] = stretchFactor;
    j["speed"] = speed;
    j["bounceBack"] = bounceBack;
    j["autoDetectImpact"] = autoDetectImpact;
    j["impactThreshold"] = impactThreshold;
    j["preserveVolume"] = preserveVolume;
    return j;
}

void SquashStretchConfig::fromJson(const nlohmann::json& j) {
    enabled = j.value("enabled", false);
    squashFactor = j.value("squashFactor", 0.7f);
    stretchFactor = j.value("stretchFactor", 1.3f);
    speed = j.value("speed", 12.f);
    bounceBack = j.value("bounceBack", 0.8f);
    autoDetectImpact = j.value("autoDetectImpact", true);
    impactThreshold = j.value("impactThreshold", 5.f);
    preserveVolume = j.value("preserveVolume", true);
}

// =========================================================
// IK BONE 2D
// =========================================================

sf::Vector2f IKBone2D::getEndPosition() const {
    float rad = angle * kPi / 180.f;
    return {
        position.x + std::cos(rad) * length,
        position.y + std::sin(rad) * length
    };
}

void IKBone2D::setAngle(float newAngle) {
    while (newAngle > 180.f) newAngle -= 360.f;
    while (newAngle < -180.f) newAngle += 360.f;
    angle = std::clamp(newAngle, minAngle, maxAngle);
}

void IKBone2D::rotate(float delta) {
    setAngle(angle + delta);
}

nlohmann::json IKBone2D::toJson() const {
    nlohmann::json j;
    j["name"] = name;
    j["length"] = length;
    j["minAngle"] = minAngle;
    j["maxAngle"] = maxAngle;
    j["angle"] = angle;
    j["x"] = position.x;
    j["y"] = position.y;
    j["weight"] = weight;
    return j;
}

void IKBone2D::fromJson(const nlohmann::json& j) {
    name = j.value("name", "");
    length = j.value("length", 20.f);
    minAngle = j.value("minAngle", -180.f);
    maxAngle = j.value("maxAngle", 180.f);
    angle = j.value("angle", 0.f);
    position = {j.value("x", 0.f), j.value("y", 0.f)};
    weight = j.value("weight", 1.f);
}

// =========================================================
// IK CHAIN 2D
// =========================================================

void IKChain2D::solveFABRIK() {
    if (bones.empty() || !enabled) return;

    const sf::Vector2f rootPos = bones[0]->position;
    float totalLength = 0.f;
    for (auto* bone : bones) totalLength += bone->length;

    sf::Vector2f toTarget = target - rootPos;
    float distToTarget = std::sqrt(toTarget.x * toTarget.x + toTarget.y * toTarget.y);

    if (distToTarget >= totalLength && distToTarget > 0.0001f) {
        float straightAngle = std::atan2(toTarget.y, toTarget.x) * 180.f / kPi;
        bones[0]->position = rootPos;
        setBoneAngle(bones[0], straightAngle);
        for (size_t i = 1; i < bones.size(); ++i) {
            bones[i]->position = bones[i - 1]->getEndPosition();
            setBoneAngle(bones[i], straightAngle);
        }
        return;
    }

    std::vector<sf::Vector2f> positions;
    positions.reserve(bones.size() + 1);
    positions.push_back(rootPos);
    for (size_t i = 0; i < bones.size(); ++i) {
        bones[i]->position = positions.back();
        positions.push_back(bones[i]->getEndPosition());
    }

    int maxIters = std::max(1, iterations);
    for (int iter = 0; iter < maxIters; ++iter) {
        // Passe arriere (cible -> racine)
        positions.back() = target;
        for (int i = (int)positions.size() - 1; i > 0; --i) {
            sf::Vector2f dir = positions[i - 1] - positions[i];
            float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
            if (len > 0.0001f) {
                dir /= len;
            } else {
                sf::Vector2f fb = rootPos - target;
                float fblen = std::sqrt(fb.x * fb.x + fb.y * fb.y);
                dir = (fblen > 0.0001f) ? (fb / fblen) : sf::Vector2f{-1.f, 0.f};
            }
            positions[i - 1] = positions[i] + dir * bones[i - 1]->length;
        }

        // Passe avant (ancrage racine -> cible)
        positions[0] = rootPos;
        for (size_t i = 1; i < positions.size(); ++i) {
            sf::Vector2f dir = positions[i] - positions[i - 1];
            float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
            if (len > 0.0001f) {
                dir /= len;
            } else {
                dir = {1.f, 0.f};
            }
            positions[i] = positions[i - 1] + dir * bones[i - 1]->length;
        }

        sf::Vector2f diff = positions.back() - target;
        if (std::sqrt(diff.x * diff.x + diff.y * diff.y) < tolerance) {
            break;
        }
    }

    bones[0]->position = rootPos;
    for (size_t i = 0; i < bones.size(); ++i) {
        if (i > 0) {
            bones[i]->position = bones[i - 1]->getEndPosition();
        }
        sf::Vector2f dir = positions[i + 1] - bones[i]->position;
        if (std::sqrt(dir.x * dir.x + dir.y * dir.y) > 0.0001f) {
            float angle = std::atan2(dir.y, dir.x) * 180.f / kPi;
            setBoneAngle(bones[i], angle);
        }
    }
}

void IKChain2D::solveCCD() {
    if (bones.empty() || !enabled) return;   // avant : une chaine d'un seul os n'etait jamais resolue

    for (size_t i = 1; i < bones.size(); ++i) {
        bones[i]->position = bones[i - 1]->getEndPosition();
    }

    int maxIters = std::max(1, iterations);
    for (int iter = 0; iter < maxIters; ++iter) {
        for (int i = (int)bones.size() - 1; i >= 0; --i) {
            IKBone2D* bone = bones[i];
            sf::Vector2f toEnd = bones.back()->getEndPosition() - bone->position;
            sf::Vector2f toTarget = target - bone->position;

            if ((toEnd.x * toEnd.x + toEnd.y * toEnd.y) < 0.0001f ||
                (toTarget.x * toTarget.x + toTarget.y * toTarget.y) < 0.0001f) {
                continue;
            }

            float angle = (std::atan2(toTarget.y, toTarget.x) - std::atan2(toEnd.y, toEnd.x)) * 180.f / kPi;
            while (angle > 180.f) angle -= 360.f;
            while (angle < -180.f) angle += 360.f;

            setBoneAngle(bone, bone->angle + angle * (1.f - stiffness));

            for (size_t j = (size_t)i + 1; j < bones.size(); ++j) {
                bones[j]->position = bones[j - 1]->getEndPosition();
            }
        }

        sf::Vector2f endPos = bones.back()->getEndPosition();
        sf::Vector2f diff = endPos - target;
        if (std::sqrt(diff.x * diff.x + diff.y * diff.y) < tolerance) {
            break;
        }
    }
}

void IKChain2D::setBoneAngle(IKBone2D* bone, float degrees) const {
    auto norm = [](float a) { while (a > 180.f) a -= 360.f; while (a < -180.f) a += 360.f; return a; };
    degrees = norm(degrees);
    if (!enableAngleConstraints) { bone->angle = degrees; return; }
    const IKBone2D* parent = nullptr;
    if (relativeAngleConstraints) {
        for (size_t i = 1; i < bones.size(); ++i)
            if (bones[i] == bone) { parent = bones[i - 1]; break; }
    }
    if (parent) {
        float rel = std::clamp(norm(degrees - parent->angle), bone->minAngle, bone->maxAngle);
        bone->angle = norm(parent->angle + rel);
    } else {
        bone->setAngle(degrees);
    }
}

void IKChain2D::solveTwoBone() {
    if (bones.size() < 2 || !enabled) return;

    IKBone2D* root = bones[0];
    IKBone2D* mid = bones[1];

    const float a = root->length;
    const float b = mid->length;
    sf::Vector2f diff = target - root->position;
    const float c = std::sqrt(diff.x * diff.x + diff.y * diff.y);
    const float angle1 = (c > 0.0001f) ? std::atan2(diff.y, diff.x) : (root->angle * kPi / 180.f);

    auto refreshTail = [&]() {   // os suivants (chaine de plus de 2 os) : replaces au bout du precedent
        for (size_t i = 2; i < bones.size(); ++i) bones[i]->position = bones[i - 1]->getEndPosition();
    };

    if (c >= a + b || a < 0.0001f || b < 0.0001f) {
        float deg = angle1 * 180.f / kPi;
        setBoneAngle(root, deg);
        mid->position = root->getEndPosition();
        setBoneAngle(mid, deg);
        refreshTail();
        return;
    }

    const float minReach = std::abs(a - b) + 0.001f;
    const float cClamped = std::max(c, minReach);
    const float cos1 = std::clamp((a * a + cClamped * cClamped - b * b) / (2.f * a * cClamped), -1.f, 1.f);
    const float cos2 = std::clamp((a * a + b * b - cClamped * cClamped) / (2.f * a * b), -1.f, 1.f);
    const float angle2 = std::acos(cos1);
    const float angle3 = std::acos(cos2);

    // Cote du pli : le coude/genou se plie vers poleVector (avant : poleVector etait ignore, pli toujours du meme cote)
    const float side = (diff.x * poleVector.y - diff.y * poleVector.x) >= 0.f ? 1.f : -1.f;
    const float rootAngleRad = angle1 + side * angle2;
    const float midAngleRad = rootAngleRad - side * (kPi - angle3);

    setBoneAngle(root, rootAngleRad * 180.f / kPi);
    mid->position = root->getEndPosition();
    setBoneAngle(mid, midAngleRad * 180.f / kPi);
    refreshTail();
}

void IKChain2D::solveFullBody() {
    if (useFABRIK) solveFABRIK();
    else solveCCD();
}

void IKChain2D::solve() {
    // Etirement : si la cible est hors de portee, les os s'allongent (au plus maxStretch)
    std::vector<float> savedLengths;
    if (enableStretch && !bones.empty()) {
        float total = 0.f;
        for (auto* b : bones) total += b->length;
        sf::Vector2f d = target - bones[0]->position;
        float dist = std::sqrt(d.x * d.x + d.y * d.y);
        if (total > 0.0001f && dist > total) {
            float scale = std::min(dist / total, std::max(1.f, maxStretch));
            for (auto* b : bones) { savedLengths.push_back(b->length); b->length *= scale; }
        }
    }

    switch (mode) {
        case IKMode::CCD:      solveCCD(); break;
        case IKMode::TwoBone:  solveTwoBone(); break;
        case IKMode::FullBody: solveFullBody(); break;
        case IKMode::FABRIK:
        default:               solveFABRIK(); break;
    }

    for (size_t i = 0; i < savedLengths.size(); ++i) bones[i]->length = savedLengths[i];
}

nlohmann::json IKChain2D::toJson() const {
    nlohmann::json j;
    j["name"] = name;
    j["target"] = {{"x", target.x}, {"y", target.y}};
    j["poleVector"] = {{"x", poleVector.x}, {"y", poleVector.y}};
    j["iterations"] = iterations;
    j["tolerance"] = tolerance;
    j["enabled"] = enabled;
    j["stiffness"] = stiffness;
    j["mode"] = static_cast<int>(mode);
    j["useFABRIK"] = useFABRIK;
    j["enableAngleConstraints"] = enableAngleConstraints;
    j["relativeAngleConstraints"] = relativeAngleConstraints;
    j["enableStretch"] = enableStretch;
    j["maxStretch"] = maxStretch;
    j["bones"] = nlohmann::json::array();   // avant : les os n'etaient pas sauvegardes
    for (const auto* bone : bones) j["bones"].push_back(bone->toJson());
    return j;
}

void IKChain2D::fromJson(const nlohmann::json& j) {
    name = j.value("name", "");
    if (j.contains("target")) {
        target.x = j["target"].value("x", 0.f);
        target.y = j["target"].value("y", 0.f);
    }
    if (j.contains("poleVector")) {
        poleVector.x = j["poleVector"].value("x", 0.f);
        poleVector.y = j["poleVector"].value("y", -1.f);
    }
    iterations = j.value("iterations", 10);
    tolerance = j.value("tolerance", 0.01f);
    enabled = j.value("enabled", true);
    stiffness = j.value("stiffness", 0.5f);
    mode = static_cast<IKMode>(j.value("mode", 0));
    useFABRIK = j.value("useFABRIK", true);
    enableAngleConstraints = j.value("enableAngleConstraints", true);
    relativeAngleConstraints = j.value("relativeAngleConstraints", true);
    enableStretch = j.value("enableStretch", false);
    maxStretch = j.value("maxStretch", 1.2f);
    // les os sont recrees par AnimationSystem::fromJson (il en possede le stockage)
}

// =========================================================
// ANIMATION TRANSITION - JSON
// =========================================================

nlohmann::json AnimationTransition::toJson() const {
    nlohmann::json j;
    j["from"] = fromAnimation;
    j["to"] = toAnimation;
    j["type"] = static_cast<int>(type);
    j["duration"] = duration;
    j["delay"] = delay;
    j["condition"] = condition;
    return j;
}

void AnimationTransition::fromJson(const nlohmann::json& j) {
    fromAnimation = j.value("from", "");
    toAnimation = j.value("to", "");
    type = static_cast<AnimationTransitionType>(j.value("type", 0));
    duration = j.value("duration", 0.2f);
    delay = j.value("delay", 0.f);
    condition = j.value("condition", "");
}

// =========================================================
// BLEND CURVE
// =========================================================

float BlendCurve::evaluate(float t) const {
    t = std::clamp(t, 0.f, 1.f);

    switch (type) {
        case CurveType::Linear:
            return t;
        case CurveType::EaseIn:
            return t * t;
        case CurveType::EaseOut:
            return t * (2.f - t);
        case CurveType::EaseInOut:
            return t < 0.5f ? 2.f * t * t : 1.f - std::pow(-2.f * t + 2.f, 2.f) / 2.f;
        case CurveType::Custom:
            if (customFunc) return customFunc(t);
            return t;
        default:
            return t;
    }
}

nlohmann::json BlendCurve::toJson() const {
    nlohmann::json j;
    j["type"] = static_cast<int>(type);
    if (type == CurveType::Custom && customFunc) {
        j["custom"] = true;
    }
    return j;
}

void BlendCurve::fromJson(const nlohmann::json& j) {
    type = static_cast<CurveType>(j.value("type", 0));
}

// =========================================================
// ANIMATION LAYER - JSON
// =========================================================

nlohmann::json AnimationLayer::toJson() const {
    nlohmann::json j;
    j["name"] = name;
    j["weight"] = weight;
    j["additive"] = additive;
    j["enabled"] = enabled;
    j["masks"] = masks;
    return j;
}

void AnimationLayer::fromJson(const nlohmann::json& j) {
    name = j.value("name", "");
    weight = j.value("weight", 100);
    additive = j.value("additive", false);
    enabled = j.value("enabled", true);
    if (j.contains("masks")) {
        for (const auto& mask : j["masks"]) {
            masks.push_back(mask.get<std::string>());
        }
    }
}

// =========================================================
// FRAME EVENT - JSON
// =========================================================

nlohmann::json FrameEvent::toJson() const {
    nlohmann::json j;
    j["frame"] = frameIndex;
    j["eventName"] = eventName;
    j["soundId"] = soundId;
    j["soundVolume"] = soundVolume;
    j["effectId"] = effectId;
    j["once"] = once;
    j["delay"] = delay;
    return j;
}

void FrameEvent::fromJson(const nlohmann::json& j) {
    frameIndex = j.value("frame", 0);
    eventName = j.value("eventName", "");
    soundId = j.value("soundId", "");
    soundVolume = j.value("soundVolume", 1.f);
    effectId = j.value("effectId", "");
    once = j.value("once", true);
    delay = j.value("delay", 0.f);
}

// =========================================================
// ANIMATION MARKER - JSON
// =========================================================

nlohmann::json AnimationMarker::toJson() const {
    nlohmann::json j;
    j["name"] = name;
    j["time"] = time;
    j["frame"] = frame;
    j["event"] = event;
    return j;
}

void AnimationMarker::fromJson(const nlohmann::json& j) {
    name = j.value("name", "");
    time = j.value("time", 0.f);
    frame = j.value("frame", 0);
    event = j.value("event", "");
}

// =========================================================
// ANIMATION - JSON
// =========================================================

nlohmann::json Animation::toJson() const {
    nlohmann::json j;
    j["name"] = name;
    j["tags"] = tags;
    j["type"] = static_cast<int>(type);
    j["frameWidth"] = frameWidth;
    j["frameHeight"] = frameHeight;
    j["row"] = row;
    j["frameCount"] = frameCount;
    j["frameTime"] = frameTime;
    j["repeat"] = repeat;
    j["direction"] = static_cast<int>(direction);
    j["speed"] = speed;
    j["frameTextureIds"] = frameTextureIds;
    j["customFrameTimes"] = customFrameTimes;
    j["squashStretch"] = squashStretch.toJson();
    j["soundId"] = soundId;
    j["soundVolume"] = soundVolume;
    j["soundFrame"] = soundFrame;
    j["texturePath"] = texturePath;
    j["duration"] = duration;
    j["loopSound"] = loopSound;
    nlohmann::json colliderFrames = nlohmann::json::array();
    for (const auto& frame : frameColliders) {
        nlohmann::json colliders = nlohmann::json::array();
        for (const auto& collider : frame) {
            const auto& shape = collider.shape;
            nlohmann::json vertices = nlohmann::json::array();
            for (const auto& vertex : shape.vertices) {
                vertices.push_back({vertex.x, vertex.y});
            }
            nlohmann::json normals = nlohmann::json::array();
            for (const auto& normal : shape.normals) {
                normals.push_back({normal.x, normal.y});
            }
            colliders.push_back({
                {"name", collider.name},
                {"semantic", collider.semantic},
                {"shape", {
                    {"type", static_cast<int>(shape.type)},
                    {"size", {shape.size.x, shape.size.y}},
                    {"radius", shape.radius},
                    {"capsuleRadius", shape.capsuleRadius},
                    {"capsuleHeight", shape.capsuleHeight},
                    {"vertices", std::move(vertices)},
                    {"normals", std::move(normals)},
                    {"edges", shape.edges},
                    {"start", {shape.start.x, shape.start.y}},
                    {"end", {shape.end.x, shape.end.y}},
                    {"point", {shape.point.x, shape.point.y}},
                    {"offset", {shape.offset.x, shape.offset.y}},
                    {"rotation", shape.rotation}
                }}
            });
        }
        colliderFrames.push_back(std::move(colliders));
    }
    j["frameColliders"] = std::move(colliderFrames);
    for (const auto& r : frameRects) j["frameRects"].push_back({r.position.x, r.position.y, r.size.x, r.size.y});
    for (const auto& m : markers) j["markers"].push_back(m.toJson());
    for (const auto& pe : particleEvents) j["particleEvents"].push_back({{"frame", pe.first}, {"id", pe.second}});

    for (const auto& event : frameEvents) {
        j["frameEvents"].push_back(event.toJson());
    }

    for (const auto& trans : transitions) {
        j["transitions"].push_back(trans.toJson());
    }

    return j;
}

void Animation::fromJson(const nlohmann::json& j) {
    name = j.value("name", "");
    tags = j.value("tags", std::vector<std::string>{});
    type = static_cast<AnimationType>(j.value("type", 0));
    frameWidth = j.value("frameWidth", 0);
    frameHeight = j.value("frameHeight", 0);
    row = j.value("row", 0);
    frameCount = j.value("frameCount", 0);
    frameTime = j.value("frameTime", 0.f);
    repeat = j.value("repeat", true);
    direction = static_cast<AnimationDirection>(j.value("direction", 0));
    speed = j.value("speed", 1.f);

    if (j.contains("frameTextureIds")) {
        for (const auto& id : j["frameTextureIds"]) {
            frameTextureIds.push_back(id.get<std::string>());
        }
    }

    if (j.contains("customFrameTimes")) {
        for (const auto& time : j["customFrameTimes"]) {
            customFrameTimes.push_back(time.get<float>());
        }
    }

    if (j.contains("squashStretch")) {
        squashStretch.fromJson(j["squashStretch"]);
    }

    soundId = j.value("soundId", "");
    soundVolume = j.value("soundVolume", 1.f);
    soundFrame = j.value("soundFrame", 0);
    texturePath = j.value("texturePath", "");   // la texture est (re)chargee par AnimationSystem::fromJson
    duration = j.value("duration", 0.f);
    loopSound = j.value("loopSound", false);
    if (type == AnimationType::Procedural) procedural = false;   // la fonction ne peut pas etre sauvegardee

    if (j.contains("frameRects")) {
        for (const auto& r : j["frameRects"]) {
            if (r.is_array() && r.size() == 4) frameRects.push_back(sf::IntRect({r[0].get<int>(), r[1].get<int>()}, {r[2].get<int>(), r[3].get<int>()}));
        }
    }
    if (j.contains("frameColliders")) {
        const auto readVector = [](const nlohmann::json& value) {
            return sf::Vector2f{value.at(0).get<float>(), value.at(1).get<float>()};
        };
        for (const auto& frameJson : j["frameColliders"]) {
            std::vector<AnimationFrameCollider> frame;
            for (const auto& colliderJson : frameJson) {
                AnimationFrameCollider collider;
                collider.name = colliderJson.value("name", std::string{});
                collider.semantic = colliderJson.value("semantic", std::string{});
                const auto& shapeJson = colliderJson.at("shape");
                auto& shape = collider.shape;
                shape.type = static_cast<Physics::CollisionShape>(
                    shapeJson.value("type", static_cast<int>(Physics::CollisionShape::Box)));
                if (shapeJson.contains("size")) shape.size = readVector(shapeJson["size"]);
                shape.radius = shapeJson.value("radius", 0.f);
                shape.capsuleRadius = shapeJson.value("capsuleRadius", 0.f);
                shape.capsuleHeight = shapeJson.value("capsuleHeight", 0.f);
                if (shapeJson.contains("vertices")) {
                    for (const auto& vertex : shapeJson["vertices"]) {
                        shape.vertices.push_back(readVector(vertex));
                    }
                }
                if (shapeJson.contains("normals")) {
                    for (const auto& normal : shapeJson["normals"]) {
                        shape.normals.push_back(readVector(normal));
                    }
                }
                shape.edges = shapeJson.value("edges", std::vector<float>{});
                if (shapeJson.contains("start")) shape.start = readVector(shapeJson["start"]);
                if (shapeJson.contains("end")) shape.end = readVector(shapeJson["end"]);
                if (shapeJson.contains("point")) shape.point = readVector(shapeJson["point"]);
                if (shapeJson.contains("offset")) shape.offset = readVector(shapeJson["offset"]);
                shape.rotation = shapeJson.value("rotation", 0.f);
                frame.push_back(std::move(collider));
            }
            frameColliders.push_back(std::move(frame));
        }
    }
    if (j.contains("markers")) {
        for (const auto& m : j["markers"]) { AnimationMarker am; am.fromJson(m); markers.push_back(am); }
    }
    if (j.contains("particleEvents")) {
        for (const auto& pe : j["particleEvents"]) particleEvents.push_back({pe.value("frame", 0), pe.value("id", "")});
    }

    if (j.contains("frameEvents")) {
        for (const auto& event : j["frameEvents"]) {
            FrameEvent fe;
            fe.fromJson(event);
            frameEvents.push_back(fe);
        }
    }

    if (j.contains("transitions")) {
        for (const auto& trans : j["transitions"]) {
            AnimationTransition at;
            at.fromJson(trans);
            transitions.push_back(at);
        }
    }
}

void Animation::reset() {
    // Une animation a l'envers demarre a la derniere frame (avant : frame 0, donc elle se terminait aussitot)
    currentFrame = (direction == AnimationDirection::Backward && frameCount > 0) ? frameCount - 1 : 0;
    elapsed = 0.f;
    totalTime = 0.f;
    finished = false;
    playing = true;
    paused = false;
    loopCount = 0;
    blendWeight = 1.f;
    blendTarget = 1.f;
    pingPongDir = 1;
    currentShakeFrame = 0;
    lastShakeOffset = {0.f, 0.f};
    for (auto& event : frameEvents) {
        event.triggered = false;
    }
    delayedActions.clear();
}

float Animation::getCurrentFrameTime() const {
    // Duree reelle d'une frame (vitesse comprise). Vitesse nulle ou negative : tres lent plutot qu'une division par zero.
    const float s = speed > 0.0001f ? speed : 0.0001f;
    if (!customFrameTimes.empty() && currentFrame >= 0 && currentFrame < (int)customFrameTimes.size()) {
        return customFrameTimes[currentFrame] / s;
    }
    return frameTime / s;
}

float Animation::getTotalDuration() const {
    if (procedural || type == AnimationType::Procedural) {
        return duration > 0.f ? duration : frameTime * frameCount;
    }
    float total = 0.f;
    for (int i = 0; i < frameCount; ++i) {
        total += (i < (int)customFrameTimes.size()) ? customFrameTimes[i] : frameTime;
    }
    return total;
}

float Animation::getProgress() const {
    if (finished) return 1.f;
    if (procedural || type == AnimationType::Procedural) {
        float d = getTotalDuration();
        return d > 0.0001f ? std::clamp(totalTime / d, 0.f, 1.f) : 0.f;
    }
    if (frameCount <= 0) return 0.f;
    // Progression continue : frame courante + fraction ecoulee de la frame (avant : sautait de frame en frame)
    float rawFrameTime = (!customFrameTimes.empty() && currentFrame >= 0 && currentFrame < (int)customFrameTimes.size())
                         ? customFrameTimes[currentFrame] : frameTime;
    float frac = rawFrameTime > 0.0001f ? std::clamp(elapsed * speed * timeScale / rawFrameTime, 0.f, 1.f) : 0.f;
    float p = (currentFrame + frac) / frameCount;
    if (direction == AnimationDirection::Backward) p = 1.f - p;
    return std::clamp(p, 0.f, 1.f);
}

int Animation::getFrameAtTime(float time) const {
    if (frameCount <= 0) return 0;
    if (time <= 0.f) return 0;
    float acc = 0.f;
    for (int i = 0; i < frameCount; ++i) {   // tient compte des durees par frame
        acc += (i < (int)customFrameTimes.size()) ? customFrameTimes[i] : frameTime;
        if (time < acc) return i;
    }
    return frameCount - 1;
}

// =========================================================
// ANIMATION STATE MACHINE
// =========================================================

void AnimationStateMachine::addState(const std::string& state, const std::string& animation) {
    stateAnimations[state] = animation;
}

void AnimationStateMachine::addTransition(const std::string& from, const std::string& to,
                                           const std::string& condition, float duration) {
    AnimationTransition trans;
    trans.fromAnimation = from;
    trans.toAnimation = to;
    trans.duration = duration;
    trans.condition = condition;   // avant : la condition etait ignoree et la 1re transition partait toujours
    transitions[from].push_back(trans);
}

// Conditions : "finished" (ou vide) | "param" | "!param" | "param>0.5" (>, <, >=, <=, ==, !=) | declencheur
bool AnimationStateMachine::evaluateCondition(const std::string& rawCondition, AnimationSystem& animSystem, bool consume) {
    auto trim = [](std::string s) {
        size_t a = s.find_first_not_of(" \t");
        size_t b = s.find_last_not_of(" \t");
        return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
    };
    std::string cond = trim(rawCondition);
    if (cond.empty() || cond == "finished") return animSystem.isFinished(target);

    static const char* ops[] = {">=", "<=", "==", "!=", ">", "<"};
    for (const char* op : ops) {
        size_t pos = cond.find(op);
        if (pos == std::string::npos) continue;
        std::string name = trim(cond.substr(0, pos));
        float rhs = 0.f;
        try { rhs = std::stof(trim(cond.substr(pos + std::string(op).size()))); } catch (...) { return false; }
        float v = getParam(name);
        std::string o = op;
        if (o == ">=") return v >= rhs;
        if (o == "<=") return v <= rhs;
        if (o == "==") return std::abs(v - rhs) < 0.0001f;
        if (o == "!=") return std::abs(v - rhs) >= 0.0001f;
        if (o == ">")  return v > rhs;
        return v < rhs;
    }

    bool negate = false;
    if (cond[0] == '!') { negate = true; cond = trim(cond.substr(1)); }
    auto trig = triggers.find(cond);
    if (trig != triggers.end()) {
        if (consume) triggers.erase(trig);
        return !negate;
    }
    bool v = getParam(cond) != 0.f;
    return negate ? !v : v;
}

void AnimationStateMachine::update(float dt, AnimationSystem& animSystem) {
    (void)dt;
    auto it = transitions.find(currentState);
    if (it == transitions.end()) return;

    for (const auto& trans : it->second) {
        if (!evaluateCondition(trans.condition, animSystem, true)) continue;
        const std::string newState = trans.toAnimation;
        if (newState == currentState) break;
        setState(newState);
        auto anim = stateAnimations.find(newState);   // avant : l'etat changeait mais aucune animation n'etait lancee
        if (anim != stateAnimations.end()) {
            if (trans.duration > 0.f) animSystem.playWithTransition(anim->second, trans.duration, target);
            else animSystem.play(anim->second, target);
        }
        break;
    }
}

void AnimationStateMachine::setState(const std::string& state) {
    if (currentState == state) return;
    previousState = currentState;
    currentState = state;
}

nlohmann::json AnimationStateMachine::toJson() const {
    nlohmann::json j;
    j["name"] = name;
    j["initialState"] = initialState;
    j["currentState"] = currentState;
    j["target"] = target;
    j["stateAnimations"] = stateAnimations;
    for (const auto& pair : transitions)
        for (const auto& tr : pair.second) j["transitions"][pair.first].push_back(tr.toJson());
    return j;
}

void AnimationStateMachine::fromJson(const nlohmann::json& j) {
    name = j.value("name", "");
    initialState = j.value("initialState", "");
    currentState = j.value("currentState", "");
    target = j.value("target", "default");
    if (j.contains("stateAnimations")) stateAnimations = j["stateAnimations"].get<std::unordered_map<std::string, std::string>>();
    if (j.contains("transitions")) {
        for (const auto& [state, list] : j["transitions"].items()) {
            for (const auto& trj : list) {
                AnimationTransition tr;
                tr.fromJson(trj);
                transitions[state].push_back(tr);
            }
        }
    }
}

// =========================================================
// ANIMATION SYSTEM - AJOUT D'ANIMATIONS
// =========================================================

AnimationSystem::AnimationSystem() {
    WIN_LOG_INFO("AnimationSystem created");
}

AnimationSystem::~AnimationSystem() {
    WIN_LOG_INFO("AnimationSystem destroyed");
}

SpriteSheetCutter& AnimationSystem::createCutter(const std::string& name, const std::string& imagePath) {
    auto cutter = std::make_unique<SpriteSheetCutter>();
    cutter->loadFromFile(imagePath);
    m_cutters[name] = std::move(cutter);
    return *m_cutters[name];
}

SpriteSheetCutter* AnimationSystem::getCutter(const std::string& name) {
    auto it = m_cutters.find(name);
    return it != m_cutters.end() ? it->second.get() : nullptr;
}

bool AnimationSystem::cutSpriteSheet(const std::string& cutterName, const SpriteSheetCutterConfig& config) {
    auto* cutter = getCutter(cutterName);
    if (!cutter) return false;
    cutter->setConfig(config);
    cutter->cut();
    return true;
}

bool AnimationSystem::loadSpriteSheetFrames(const std::string& cutterName, const std::string& jsonPath) {
    auto* cutter = getCutter(cutterName);
    if (!cutter) return false;
    return cutter->importFromJson(jsonPath);
}

void AnimationSystem::addAnimationFromCutter(const std::string& animName, const std::string& cutterName,
                                              int startFrame, int endFrame, float fps) {
    auto* cutter = getCutter(cutterName);
    if (!cutter) { WIN_LOG_WARNING("addAnimationFromCutter : decoupeur inconnu '" + cutterName + "'"); return; }

    const auto& framesInfo = cutter->getFrames();
    if (framesInfo.empty()) { WIN_LOG_WARNING("addAnimationFromCutter : aucune frame (cutSpriteSheet d'abord) pour '" + animName + "'"); return; }

    int start = startFrame >= 0 ? startFrame : 0;
    int end = endFrame >= 0 ? endFrame : (int)framesInfo.size() - 1;
    m_animations[animName] = makeCutterAnimation(animName, cutter->getTexture(), framesInfo, start, end, fps);
}

void AnimationSystem::addAnimationFromCutterWithConfig(const std::string& animName, const std::string& cutterName,
                                                        const SpriteSheetCutterConfig& config, float fps) {
    cutSpriteSheet(cutterName, config);
    addAnimationFromCutter(animName, cutterName, -1, -1, fps);
}

void AnimationSystem::addSpritesheet(const std::string& name, int frameWidth, int frameHeight,
                                      int frameCount, float fps, int row, bool repeat,
                                      AnimationDirection direction) {
    Animation anim;
    anim.name = name;
    anim.type = AnimationType::Spritesheet;
    anim.frameWidth = frameWidth;
    anim.frameHeight = frameHeight;
    anim.frameCount = frameCount;
    anim.frameTime = fpsToTime(fps);
    anim.row = row;
    anim.repeat = repeat;
    anim.direction = direction;
    anim.speed = 1.f;
    m_animations[name] = anim;
    WIN_LOG_INFO("Added legacy spritesheet animation (no auto-texture): " + name);
}

void AnimationSystem::addSpritesheet(const std::string& name, const std::string& texturePath, int frameWidth, int frameHeight,
                                      int frameCount, float fps, int row, bool repeat,
                                      AnimationDirection direction) {
    Animation anim;
    anim.name = name;
    anim.type = AnimationType::Spritesheet;
    anim.texturePath = texturePath;
    anim.texture = loadTextureCached(texturePath);
    if (!anim.texture) {
        WIN_LOG_ERROR("Failed to load spritesheet texture: " + texturePath);
    } else if (frameCount <= 0 && frameWidth > 0) {
        frameCount = (int)anim.texture->getSize().x / frameWidth;   // nombre de frames deduit de la largeur
    }
    anim.frameWidth = frameWidth;
    anim.frameHeight = frameHeight;
    anim.frameCount = frameCount;
    anim.frameTime = fpsToTime(fps);
    anim.row = row;
    anim.repeat = repeat;
    anim.direction = direction;
    anim.speed = 1.f;
    m_animations[name] = anim;
    WIN_LOG_INFO("Added auto-managed spritesheet animation: " + name);
}

void AnimationSystem::addSpritesheetAuto(const std::string& name, const std::string& texturePath,
                                          const SpriteSheetCutterConfig& config, float fps) {
    auto& cutter = createCutter(name + "_cutter", texturePath);
    cutter.setConfig(config);
    cutter.cut();
    addAnimationFromCutter(name, name + "_cutter", -1, -1, fps);
    WIN_LOG_INFO("Added auto-cut spritesheet animation: " + name);
}

void AnimationSystem::addFrames(const std::string& name, std::vector<sf::Texture*> rawFrames, float fps, bool repeat, AnimationDirection direction) {
    std::vector<std::shared_ptr<sf::Texture>> smartFrames;
    for (auto* ptr : rawFrames) {
        // Enveloppe avec un empty deleter pour �viter les memory leaks de l'user code, sans corrompre ceux de l'user.
        smartFrames.push_back(std::shared_ptr<sf::Texture>(ptr, [](sf::Texture*){}));
    }
    addFrames(name, smartFrames, fps, repeat, direction);
}

void AnimationSystem::addFrames(const std::string& name, std::vector<std::shared_ptr<sf::Texture>> frames,
                                 float fps, bool repeat, AnimationDirection direction) {
    Animation anim;
    anim.name = name;
    anim.type = AnimationType::Frames;
    anim.frames = frames;
    anim.frameCount = (int)frames.size();
    anim.frameTime = fpsToTime(fps);
    anim.repeat = repeat;
    anim.direction = direction;
    anim.speed = 1.f;
    m_animations[name] = anim;
    WIN_LOG_INFO("Added frames animation: " + name);
}

void AnimationSystem::addFramesWithIds(const std::string& name, const std::vector<std::string>& textureIds,
                                        float fps, bool repeat, AnimationDirection direction) {
    Animation anim;
    anim.name = name;
    anim.type = AnimationType::Frames;
    anim.frameTextureIds = textureIds;
    anim.frameCount = (int)textureIds.size();
    anim.frameTime = fpsToTime(fps);
    anim.repeat = repeat;
    anim.direction = direction;
    anim.speed = 1.f;
    m_animations[name] = anim;
    WIN_LOG_INFO("Added frames animation with IDs: " + name);
}

void AnimationSystem::addFramesWithTimes(const std::string& name, std::vector<sf::Texture*> rawFrames,
                                          std::vector<float> frameTimes, bool repeat,
                                          AnimationDirection direction) {
    std::vector<std::shared_ptr<sf::Texture>> smartFrames;
    for (auto* ptr : rawFrames) {
        smartFrames.push_back(std::shared_ptr<sf::Texture>(ptr, [](sf::Texture*){}));
    }
    Animation anim;
    anim.name = name;
    anim.type = AnimationType::Frames;
    anim.frames = smartFrames;
    anim.customFrameTimes = frameTimes;
    anim.frameCount = (int)smartFrames.size();
    anim.repeat = repeat;
    anim.direction = direction;
    anim.speed = 1.f;
    m_animations[name] = anim;
    WIN_LOG_INFO("Added timed frames animation: " + name);
}

void AnimationSystem::addProceduralAnimation(const std::string& name, int frameCount, float duration,
                                              std::function<void(float, float, sf::Sprite&)> func,
                                              bool repeat) {
    Animation anim;
    anim.name = name;
    anim.type = AnimationType::Procedural;
    anim.frameCount = frameCount;
    anim.frameTime = frameCount > 0 ? duration / frameCount : duration;
    anim.procedural = true;
    anim.proceduralFunc = func;
    anim.repeat = repeat;
    anim.duration = duration;
    m_animations[name] = anim;
    WIN_LOG_INFO("Added procedural animation: " + name);
}

void AnimationSystem::addAnimation(const Animation& anim) {
    m_animations[anim.name] = anim;
}

bool AnimationSystem::hasAnimation(const std::string& name) const {
    return m_animations.find(name) != m_animations.end();
}

Animation& AnimationSystem::getAnimation(const std::string& name) {
    return m_animations.at(name);
}

void AnimationSystem::runOrDefer(std::function<void()> op) {
    if (m_updateDepth > 0) m_pendingOperations.push_back(std::move(op));
    else op();
}

void AnimationSystem::executePending() {
    // Une operation differee peut en differer d'autres : on boucle jusqu'a vider la liste
    while (!m_pendingOperations.empty()) {
        auto ops = std::move(m_pendingOperations);
        m_pendingOperations.clear();
        for (auto& op : ops) op();
    }
}

void AnimationSystem::stopNow(const std::string& target) {
    clearTransitionState(target);
    m_activeAnimations.erase(target);
}

void AnimationSystem::removeAnimation(const std::string& name) {
    // Differe si on est dans update() (un callback peut appeler removeAnimation : l'entree en cours serait detruite)
    runOrDefer([this, name]() {
        for (auto it = m_activeAnimations.begin(); it != m_activeAnimations.end(); ) {
            if (it->second.name == name) {
                clearTransitionState(it->first);
                it = m_activeAnimations.erase(it);
            } else {
                ++it;
            }
        }
        for (auto it = m_layerInstances.begin(); it != m_layerInstances.end(); ) {
            if (it->second.name == name) it = m_layerInstances.erase(it);
            else ++it;
        }
        m_animations.erase(name);
    });
}

// =========================================================
// SQUASH & STRETCH
// =========================================================

void AnimationSystem::enableSquashStretch(const std::string& animName, const SquashStretchConfig& config) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        it->second.squashStretch = config;
        it->second.squashStretch.enabled = true;
    }
}

void AnimationSystem::disableSquashStretch(const std::string& animName) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        it->second.squashStretch.enabled = false;
    }
}

namespace {
// L'echelle du sprite appartient a l'utilisateur (flip, zoom...) : on la memorise et on MULTIPLIE par le squash.
// Si l'utilisateur change l'echelle entre deux appels, la nouvelle valeur devient la base.
sf::Vector2f squashBaseScale(SquashStretchState& st, const sf::Sprite& sprite) {
    sf::Vector2f cur = sprite.getScale();
    if (!st.hasBase || cur != st.lastWritten) {
        st.baseScale = cur;
        st.hasBase = true;
    }
    return st.baseScale;
}

void squashWrite(SquashStretchState& st, sf::Sprite& sprite) {
    sf::Vector2f s = {st.baseScale.x * st.currentScaleX, st.baseScale.y * st.currentScaleY};
    sprite.setScale(s);
    st.lastWritten = sprite.getScale();
}
} // namespace

void AnimationSystem::applySquashStretch(sf::Sprite& sprite, float velocity, const std::string& target) {
    if (!m_squashStretchEnabled) return;
    auto it = m_activeAnimations.find(target);
    if (it == m_activeAnimations.end() || !it->second.squashStretch.enabled) return;

    auto& config = it->second.squashStretch;
    auto& state = m_squashStretchStates[target];
    squashBaseScale(state, sprite);

    float stretch = 1.f + std::abs(velocity) / 100.f * (config.stretchFactor - 1.f);
    float squash = 1.f / stretch;

    if (velocity > config.impactThreshold) {
        state.targetScaleX = stretch;
        state.targetScaleY = squash;
    } else if (velocity < -config.impactThreshold) {
        state.targetScaleX = squash;
        state.targetScaleY = stretch;
    } else {
        state.targetScaleX = 1.f;
        state.targetScaleY = 1.f;
    }

    float alpha = std::clamp(config.speed * m_deltaTime, 0.f, 1.f);
    state.currentScaleX += (state.targetScaleX - state.currentScaleX) * alpha;
    state.currentScaleY += (state.targetScaleY - state.currentScaleY) * alpha;

    if (config.preserveVolume) {
        if (std::abs(state.currentScaleX) < 0.01f) state.currentScaleX = 0.01f;
        state.currentScaleY = 1.f / state.currentScaleX;
    }

    squashWrite(state, sprite);
}

void AnimationSystem::applyImpact(sf::Sprite& sprite, float force, const std::string& target) {
    if (!m_squashStretchEnabled) return;
    auto it = m_activeAnimations.find(target);
    if (it == m_activeAnimations.end() || !it->second.squashStretch.enabled) return;

    auto& config = it->second.squashStretch;
    auto& state = m_squashStretchStates[target];
    squashBaseScale(state, sprite);

    float squashY = std::clamp(1.f - (force * (1.f - config.squashFactor)), 0.35f, 1.0f);
    float squashX = 1.f / squashY;
    state.currentScaleX = squashX;
    state.currentScaleY = squashY;
    state.targetScaleX = squashX;
    state.targetScaleY = squashY;
    squashWrite(state, sprite);
}

void AnimationSystem::updateSquashStretch(float dt) {
    m_deltaTime = dt;
}

// =========================================================
// INVERSE KINEMATICS
// =========================================================

IKChain2D& AnimationSystem::createIKChain(const std::string& name, const sf::Vector2f& start, float boneLength, int boneCount) {
    IKChain2D chain;
    chain.name = name;

    std::vector<std::unique_ptr<IKBone2D>> storage;
    IKBone2D* prev = nullptr;

    for (int i = 0; i < boneCount; ++i) {
        auto bone = std::make_unique<IKBone2D>();
        bone->name = name + "_bone_" + std::to_string(i);
        bone->length = boneLength;
        bone->angle = 90.f;   // vers le bas, comme les positions initiales (avant : angle 0 = vers la droite, incoherent)
        bone->position = prev ? prev->getEndPosition() : start;
        bone->parent = prev;
        if (prev) prev->children.push_back(bone.get());
        chain.bones.push_back(bone.get());
        prev = bone.get();
        storage.push_back(std::move(bone));
    }

    m_ikBonesStorage[name] = std::move(storage);
    m_ikChains[name] = chain;
    return m_ikChains[name];
}

void AnimationSystem::addIKBone(const std::string& chainName, float length, float minAngle, float maxAngle) {
    auto it = m_ikChains.find(chainName);
    if (it == m_ikChains.end()) return;

    auto& chain = it->second;
    auto& storage = m_ikBonesStorage[chainName];

    IKBone2D* parent = chain.bones.empty() ? nullptr : chain.bones.back();
    sf::Vector2f startPos = parent ? parent->getEndPosition() : sf::Vector2f(0,0);

    auto bone = std::make_unique<IKBone2D>();
    bone->name = chainName + "_bone_" + std::to_string(chain.bones.size());
    bone->length = length;
    bone->minAngle = minAngle;
    bone->maxAngle = maxAngle;
    bone->position = startPos;
    bone->angle = parent ? parent->angle : 90.f;
    bone->parent = parent;

    if (parent) {
        parent->children.push_back(bone.get());
    }

    chain.bones.push_back(bone.get());
    storage.push_back(std::move(bone));
}

void AnimationSystem::setIKTarget(const std::string& chainName, const sf::Vector2f& target) {
    auto it = m_ikChains.find(chainName);
    if (it != m_ikChains.end()) {
        it->second.target = target;
    }
}

void AnimationSystem::setIKPoleVector(const std::string& chainName, const sf::Vector2f& pole) {
    auto it = m_ikChains.find(chainName);
    if (it != m_ikChains.end()) {
        it->second.poleVector = pole;
    }
}

void AnimationSystem::setIKEnabled(const std::string& chainName, bool enabled) {
    auto it = m_ikChains.find(chainName);
    if (it != m_ikChains.end()) {
        it->second.enabled = enabled;
    }
}

void AnimationSystem::setIKMode(const std::string& chainName, IKMode mode) {
    auto it = m_ikChains.find(chainName);
    if (it != m_ikChains.end()) {
        it->second.mode = mode;
    }
}

void AnimationSystem::updateIK(const std::string& chainName) {
    auto it = m_ikChains.find(chainName);
    if (it != m_ikChains.end()) {
        it->second.solve();
    }
}

void AnimationSystem::updateAllIK(float dt) {
    (void)dt;
    for (auto& pair : m_ikChains) {
        if (pair.second.enabled) {
            int origIter = pair.second.iterations;
            pair.second.iterations = std::max(1, (int)std::round(origIter * m_ikIterationsMultiplier));
            pair.second.solve();
            pair.second.iterations = origIter;
        }
    }
}

IKChain2D* AnimationSystem::getIKChain(const std::string& name) {
    auto it = m_ikChains.find(name);
    return it != m_ikChains.end() ? &it->second : nullptr;
}

// =========================================================
// LAYERS
// =========================================================

void AnimationSystem::addLayer(const std::string& name, int weight, bool additive) {
    AnimationLayer layer;
    layer.name = name;
    layer.weight = weight;
    layer.targetWeight = (float)weight;
    layer.currentWeight = (float)weight;
    layer.additive = additive;
    m_layers[name] = layer;
    if (std::find(m_layerOrder.begin(), m_layerOrder.end(), name) == m_layerOrder.end())   // pas de doublon
        m_layerOrder.push_back(name);
}

void AnimationSystem::removeLayer(const std::string& name) {
    m_layers.erase(name);
    m_layerInstances.erase(name);
    m_layerAnimations.erase(name);
    m_layerTimers.erase(name);
    m_layerOrder.erase(std::remove(m_layerOrder.begin(), m_layerOrder.end(), name), m_layerOrder.end());
}

void AnimationSystem::setLayerWeight(const std::string& name, int weight) {
    auto it = m_layers.find(name);
    if (it != m_layers.end()) {
        it->second.weight = weight;
        it->second.targetWeight = (float)weight;
    }
}

void AnimationSystem::setLayerBlendSpeed(const std::string& name, float speed) {
    auto it = m_layers.find(name);
    if (it != m_layers.end()) {
        it->second.blendSpeed = speed;
    }
}

void AnimationSystem::setLayerEnabled(const std::string& name, bool enabled) {
    auto it = m_layers.find(name);
    if (it != m_layers.end()) {
        it->second.enabled = enabled;
    }
}

void AnimationSystem::setLayerBlendMode(const std::string& name, BlendMode mode) {
    auto it = m_layers.find(name);
    if (it != m_layers.end()) {
        it->second.blendMode = mode;
    }
}

void AnimationSystem::playOnLayer(const std::string& layerName, const std::string& animName, bool loop) {
    auto it = m_layers.find(layerName);
    if (it == m_layers.end()) return;

    auto animIt = m_animations.find(animName);
    if (animIt == m_animations.end()) return;

    // Une instance PAR calque : le modele (m_animations) n'est plus partage ni modifie
    Animation inst = animIt->second;
    inst.reset();
    inst.repeat = loop;
    inst.instanceId = ++m_nextInstanceId;
    m_layerInstances[layerName] = std::move(inst);

    it->second.currentAnimation = animName;
    m_layerAnimations[layerName] = animName;
    m_layerTimers[layerName] = 0.f;
}

void AnimationSystem::setLayerMask(const std::string& layerName, const std::vector<std::string>& boneNames) {
    auto it = m_layers.find(layerName);
    if (it != m_layers.end()) {
        it->second.masks = boneNames;
    }
}

AnimationLayer* AnimationSystem::getLayer(const std::string& name) {
    auto it = m_layers.find(name);
    return it != m_layers.end() ? &it->second : nullptr;
}

// =========================================================
// TRANSITIONS
// =========================================================

void AnimationSystem::addTransition(const std::string& fromAnim, const std::string& toAnim,
                                     AnimationTransitionType type, float duration) {
    AnimationTransition trans;
    trans.fromAnimation = fromAnim;
    trans.toAnimation = toAnim;
    trans.type = type;
    trans.duration = duration;
    m_transitions[fromAnim + "->" + toAnim] = trans;
}

void AnimationSystem::addTransitionWithEasing(const std::string& fromAnim, const std::string& toAnim,
                                               float duration, std::function<float(float)> easing) {
    AnimationTransition trans;
    trans.fromAnimation = fromAnim;
    trans.toAnimation = toAnim;
    trans.type = AnimationTransitionType::CrossFade;
    trans.duration = duration;
    trans.easing = easing;
    m_transitions[fromAnim + "->" + toAnim] = trans;
}

void AnimationSystem::addTransition(const AnimationTransition& transition) {
    m_transitions[transition.fromAnimation + "->" + transition.toAnimation] = transition;
}

void AnimationSystem::removeTransition(const std::string& fromAnim, const std::string& toAnim) {
    m_transitions.erase(fromAnim + "->" + toAnim);
}

void AnimationSystem::clearTransitionState(const std::string& target) {
    m_transitionTimers.erase(target);
    m_transitionTargets.erase(target);
    m_transitionProgress.erase(target);
    m_transitionQueued.erase(target);
    m_transitionInstances.erase(target);
    auto it = m_activeAnimations.find(target);
    if (it != m_activeAnimations.end()) {
        it->second.blendWeight = 1.f;
        it->second.blendTarget = 1.f;
    }
}

void AnimationSystem::playWithTransition(const std::string& name, float blendTime, const std::string& target) {
    if (m_animations.find(name) == m_animations.end()) return;

    auto activeIt = m_activeAnimations.find(target);
    // Pas de fondu depuis une animation absente, identique ou deja terminee/arretee
    const bool hasCurrent = activeIt != m_activeAnimations.end() && !activeIt->second.name.empty() &&
                            activeIt->second.name != name && activeIt->second.playing && !activeIt->second.finished;
    if (!hasCurrent) {
        play(name, target);
        return;
    }

    const std::string currentAnimName = activeIt->second.name;
    const std::string key = currentAnimName + "->" + name;
    AnimationTransition tr;
    auto it = m_transitions.find(key);
    if (it != m_transitions.end()) {
        tr = it->second;
    } else if (blendTime > 0.f) {
        tr.fromAnimation = currentAnimName;
        tr.toAnimation = name;
        tr.type = AnimationTransitionType::CrossFade;
        tr.duration = blendTime;
        m_transitions[key] = tr;
    } else {
        play(name, target);
        return;
    }

    if (tr.type == AnimationTransitionType::Cut) {   // avant : Cut etait traite comme un fondu
        play(name, target);
        return;
    }

    m_transitionTargets[target] = name;
    m_transitionTimers[target] = -std::max(0.f, tr.delay);   // delai avant le debut du fondu
    m_transitionProgress[target] = 0.f;
    m_transitionQueued.erase(target);
    activeIt->second.blendTarget = 0.f;

    if (tr.onStart) tr.onStart();
}

void AnimationSystem::updateTransitionFor(const std::string& target, float dt) {
    auto timerIt = m_transitionTimers.find(target);
    if (timerIt == m_transitionTimers.end()) return;

    auto activeIt = m_activeAnimations.find(target);
    auto toIt = m_transitionTargets.find(target);
    if (activeIt == m_activeAnimations.end() || toIt == m_transitionTargets.end()) { clearTransitionState(target); return; }

    const std::string fromName = activeIt->second.name;
    const std::string toName = toIt->second;
    auto trIt = m_transitions.find(fromName + "->" + toName);
    auto tmpl = m_animations.find(toName);
    if (trIt == m_transitions.end() || tmpl == m_animations.end()) { clearTransitionState(target); return; }

    AnimationTransition tr = trIt->second;
    timerIt->second += dt;
    const float timer = timerIt->second;
    if (timer < 0.f) return;

    auto inc = m_transitionInstances.find(target);
    if (inc == m_transitionInstances.end()) {
        Animation inst = tmpl->second;
        inst.reset();
        inst.instanceId = ++m_nextInstanceId;
        inst.onceCallback = nullptr;
        inst.tintApplied = false;
        inst.blendWeight = 1.f;
        inc = m_transitionInstances.emplace(target, std::move(inst)).first;
        auto onStart = inc->second.onStart;
        if (onStart) onStart();
        if (m_onAnimationStart) m_onAnimationStart(toName);
        if (!m_transitionTimers.count(target)) return;
        inc = m_transitionInstances.find(target);
        if (inc == m_transitionInstances.end()) return;
        processFrameEvents(inc->second, -1, inc->second.currentFrame);
        inc = m_transitionInstances.find(target);
        if (inc == m_transitionInstances.end()) return;
    } else {
        updateAnimation(inc->second, dt, "transition_" + target);
        inc = m_transitionInstances.find(target);
        if (inc == m_transitionInstances.end()) return;
    }

    const float dur = std::max(0.0001f, tr.duration);
    const float progress = std::min(1.f, timer / dur);
    m_transitionProgress[target] = progress;

    float eased = progress;
    if (tr.easing) eased = tr.easing(progress);
    else if (tr.type == AnimationTransitionType::Smooth) eased = progress * progress * (3.f - 2.f * progress);
    activeIt->second.blendWeight = 1.f - eased;

    if (progress >= 1.f) {
        QueuedAnimation queued; bool hasQueued = false;
        auto q = m_transitionQueued.find(target);
        if (q != m_transitionQueued.end()) { queued = q->second; hasQueued = true; }

        Animation incoming = std::move(inc->second);
        clearTransitionState(target);
        Animation& a = m_activeAnimations[target];
        a = std::move(incoming);
        a.blendWeight = 1.f;
        if (hasQueued) { a.repeat = queued.loop; a.onceCallback = queued.onComplete; }
        if (tr.onComplete) tr.onComplete();
    }
}

void AnimationSystem::updateTransitions(float dt) {
    std::vector<std::string> keys;   // copie : les callbacks peuvent ajouter/supprimer des transitions
    keys.reserve(m_transitionTimers.size());
    for (const auto& kv : m_transitionTimers) keys.push_back(kv.first);
    for (const auto& k : keys) updateTransitionFor(k, dt);
}

bool AnimationSystem::isTransitioning(const std::string& target) const {
    return m_transitionTimers.count(target) > 0;
}

float AnimationSystem::getTransitionProgress(const std::string& target) const {
    auto it = m_transitionProgress.find(target);
    return it != m_transitionProgress.end() ? it->second : 0.f;
}

float AnimationSystem::getBlendWeight(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    return it != m_activeAnimations.end() ? it->second.blendWeight : 1.f;
}

void AnimationSystem::renderBlended(sf::RenderTarget& rt, sf::Sprite& sprite, const std::string& animTarget) {
    auto act = m_activeAnimations.find(animTarget);
    if (act == m_activeAnimations.end()) return;

    auto inc = m_transitionInstances.find(animTarget);
    if (inc == m_transitionInstances.end() || !isTransitioning(animTarget)) {
        applyToSprite(sprite, animTarget);
        rt.draw(sprite);
        return;
    }
    const sf::Color base = sprite.getColor();
    applyFrame(act->second, sprite);
    sprite.setColor(base);
    rt.draw(sprite);                               // ancienne animation, opaque

    const float w = std::clamp(1.f - act->second.blendWeight, 0.f, 1.f);
    applyFrame(inc->second, sprite);
    sprite.setColor(sf::Color(base.r, base.g, base.b, (std::uint8_t)std::lround(base.a * w)));
    rt.draw(sprite);                               // nouvelle animation qui apparaît par-dessus
    sprite.setColor(base);
}

void AnimationSystem::renderLayers(sf::RenderTarget& rt, sf::Sprite& sprite) {
    const sf::Color base = sprite.getColor();
    for (const auto& name : m_layerOrder) {
        auto l = m_layers.find(name);
        auto inst = m_layerInstances.find(name);
        if (l == m_layers.end() || inst == m_layerInstances.end()) continue;
        const AnimationLayer& layer = l->second;
        if (!layer.enabled || layer.currentWeight <= 0.f) continue;

        applyFrame(inst->second, sprite);
        const float w = std::clamp(layer.currentWeight / 100.f, 0.f, 1.f);
        sprite.setColor(sf::Color(base.r, base.g, base.b, (std::uint8_t)std::lround(base.a * w)));

        sf::RenderStates states;
        switch (layer.additive ? BlendMode::Additive : layer.blendMode) {
            case BlendMode::Additive: states.blendMode = sf::BlendAdd; break;
            case BlendMode::Multiply: states.blendMode = sf::BlendMultiply; break;
            case BlendMode::Screen:
                states.blendMode = sf::BlendMode(sf::BlendMode::Factor::One, sf::BlendMode::Factor::OneMinusSrcColor);
                break;
            default: states.blendMode = sf::BlendAlpha; break;
        }
        rt.draw(sprite, states);
    }
    sprite.setColor(base);
}

void AnimationSystem::setTransitionCallback(const std::string& fromAnim, const std::string& toAnim,
                                              std::function<void()> onStart, std::function<void()> onComplete) {
    auto key = fromAnim + "->" + toAnim;
    auto it = m_transitions.find(key);
    if (it != m_transitions.end()) {
        it->second.onStart = onStart;
        it->second.onComplete = onComplete;
    }
}

// =========================================================
// FILE D'ATTENTE
// =========================================================

void AnimationSystem::queueAnimation(const std::string& name, bool loop, float blendTime,
                                      std::function<void()> onComplete, int priority, const std::string& target) {
    QueuedAnimation qa;
    qa.name = name;
    qa.loop = loop;
    qa.blendTime = blendTime;
    qa.onComplete = onComplete;
    qa.priority = priority;
    queueAnimations({qa}, target);
}

void AnimationSystem::queueAnimations(const std::vector<QueuedAnimation>& animations, const std::string& target) {
    auto& q = m_animationQueues[target];
    for (const auto& qa : animations) {
        // Priorite la plus haute d'abord, ordre d'arrivee conserve a priorite egale (avant : priority ignore)
        auto pos = std::find_if(q.begin(), q.end(), [&](const QueuedAnimation& x) { return x.priority < qa.priority; });
        q.insert(pos, qa);
    }
    processQueue(target);   // avant : une cible au repos ne demarrait jamais la file
}

void AnimationSystem::clearQueue(const std::string& target) {
    auto it = m_animationQueues.find(target);
    if (it != m_animationQueues.end()) it->second.clear();
    m_queueProcessing[target] = false;
    m_transitionQueued.erase(target);
}

void AnimationSystem::skipToNextInQueue(const std::string& target) {
    // Termine l'animation courante sans declencher ses callbacks, puis lance la suivante (avant : retirait un element sans le jouer)
    auto it = m_activeAnimations.find(target);
    if (it != m_activeAnimations.end()) {
        it->second.onComplete = nullptr;
        it->second.onceCallback = nullptr;
        it->second.finished = true;
        it->second.playing = false;
    }
    clearTransitionState(target);
    processQueue(target);
}

bool AnimationSystem::isQueueEmpty(const std::string& target) const {
    auto it = m_animationQueues.find(target);
    return it == m_animationQueues.end() || it->second.empty();
}

void AnimationSystem::processQueue(const std::string& target) {
    if (m_queueProcessing[target]) return;
    if (isQueueEmpty(target)) return;
    if (m_transitionTimers.count(target)) return;   // un fondu est en cours : on attend sa fin

    m_queueProcessing[target] = true;

    auto& queue = m_animationQueues[target];
    while (!queue.empty()) {
        // On attend la fin d'une animation FINIE (non bouclante), meme en pause.
        // Une animation qui boucle ne se termine jamais : elle est interrompue par la file.
        auto cur = m_activeAnimations.find(target);
        if (cur != m_activeAnimations.end() && cur->second.playing && !cur->second.finished && !cur->second.repeat) break;

        QueuedAnimation qa = queue.front();
        queue.pop_front();
        if (m_animations.find(qa.name) == m_animations.end()) continue;   // nom inconnu : on passe au suivant

        if (qa.blendTime > 0.f) {
            playWithTransition(qa.name, qa.blendTime, target);
            if (m_transitionTimers.count(target)) {   // fondu : reglages appliques a la fin du fondu
                m_transitionQueued[target] = qa;
                break;
            }
        } else {
            play(qa.name, target);
        }

        auto a = m_activeAnimations.find(target);
        if (a != m_activeAnimations.end() && a->second.name == qa.name) {
            a->second.repeat = qa.loop;                 // avant : loop ignore
            a->second.onceCallback = qa.onComplete;
        }
        break;   // une seule animation a la fois ; la suivante part a la fin de celle-ci
    }

    m_queueProcessing[target] = false;
}

// =========================================================
// MACHINE D'�TAT
// =========================================================

void AnimationSystem::addStateMachine(const std::string& name, const AnimationStateMachine& sm) {
    m_stateMachines[name] = sm;
}

void AnimationSystem::setActiveStateMachine(const std::string& name) {
    auto it = m_stateMachines.find(name);
    if (it != m_stateMachines.end()) {
        m_activeStateMachine = name;
        it->second.currentState = it->second.initialState;
        it->second.triggers.clear();
        auto stateAnimIt = it->second.stateAnimations.find(it->second.currentState);
        if (stateAnimIt != it->second.stateAnimations.end()) {
            play(stateAnimIt->second, it->second.target);   // avant : toujours la cible "default"
        }
    }
}

void AnimationSystem::setStateMachineState(const std::string& state) {
    auto it = m_stateMachines.find(m_activeStateMachine);
    if (it != m_stateMachines.end()) {
        it->second.setState(state);
        auto stateAnimIt = it->second.stateAnimations.find(state);
        if (stateAnimIt != it->second.stateAnimations.end()) {
            play(stateAnimIt->second, it->second.target);
        }
    }
}

void AnimationSystem::setStateMachineParam(const std::string& name, float value) {
    auto it = m_stateMachines.find(m_activeStateMachine);
    if (it != m_stateMachines.end()) it->second.setParam(name, value);
}

void AnimationSystem::setStateMachineTrigger(const std::string& name) {
    auto it = m_stateMachines.find(m_activeStateMachine);
    if (it != m_stateMachines.end()) it->second.setTrigger(name);
}

std::string AnimationSystem::getStateMachineState() const {
    auto it = m_stateMachines.find(m_activeStateMachine);
    if (it != m_stateMachines.end()) {
        return it->second.currentState;
    }
    return "";
}

void AnimationSystem::updateStateMachine(float dt) {
    auto it = m_stateMachines.find(m_activeStateMachine);
    if (it != m_stateMachines.end()) {
        it->second.update(dt, *this);
    }
}

// =========================================================
// �V�NEMENTS
// =========================================================

void AnimationSystem::addFrameEvent(const std::string& animName, int frameIndex,
                                     std::function<void()> callback, bool once, float delay) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        FrameEvent event;
        event.frameIndex = frameIndex;
        event.callback = callback;
        event.once = once;
        event.delay = delay;
        it->second.frameEvents.push_back(event);
    }
}

void AnimationSystem::addSoundEvent(const std::string& animName, int frameIndex,
                                     const std::string& soundId, float volume, float delay) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        FrameEvent event;
        event.frameIndex = frameIndex;
        event.soundId = soundId;
        event.soundVolume = volume;
        event.delay = delay;
        it->second.frameEvents.push_back(event);
    }
}

void AnimationSystem::addEffectEvent(const std::string& animName, int frameIndex,
                                      const std::string& effectId, float delay) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        FrameEvent event;
        event.frameIndex = frameIndex;
        event.effectId = effectId;
        event.delay = delay;
        it->second.frameEvents.push_back(event);
    }
}

void AnimationSystem::addParticleEvent(const std::string& animName, int frameIndex,
                                        const std::string& particleId) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        it->second.particleEvents.push_back({frameIndex, particleId});
    }
}

void AnimationSystem::addCustomEvent(const std::string& animName, int frameIndex,
                                      const std::string& eventName, float delay) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        FrameEvent event;
        event.frameIndex = frameIndex;
        event.eventName = eventName;
        event.delay = delay;
        it->second.frameEvents.push_back(event);
    }
}

void AnimationSystem::addMarker(const std::string& animName, const std::string& markerName, float time) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        AnimationMarker marker;
        marker.name = markerName;
        marker.time = time;
        it->second.markers.push_back(marker);
    }
}

void AnimationSystem::clearFrameEvents(const std::string& animName) {
    auto it = m_animations.find(animName);
    if (it != m_animations.end()) {
        it->second.frameEvents.clear();
    }
}

void AnimationSystem::setOnStart(const std::string& name, std::function<void()> callback) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.onStart = callback;
    }
}

void AnimationSystem::setOnComplete(const std::string& name, std::function<void()> callback) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.onComplete = callback;
    }
}

void AnimationSystem::setOnLoop(const std::string& name, std::function<void(int)> callback) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.onLoop = callback;
    }
}

void AnimationSystem::setOnFrameChange(const std::string& name, std::function<void(int)> callback) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.onFrameChange = callback;
    }
}

void AnimationSystem::setOnMarker(const std::string& name, std::function<void(const AnimationMarker&)> callback) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.onMarker = callback;
    }
}

// =========================================================
// CONTR�LE MULTI-ENTIT�S
// =========================================================

void AnimationSystem::play(const std::string& name, const std::string& target) {
    auto it = m_animations.find(name);
    if (it == m_animations.end()) return;

    // Meme animation deja en cours : on la reprend seulement (retire la pause). Si elle est finie ou arretee, on la relance
    // (avant : une animation terminee n'etait jamais relancee par play()).
    auto cur = m_activeAnimations.find(target);
    if (cur != m_activeAnimations.end() && cur->second.name == name && cur->second.playing && !cur->second.finished) {
        cur->second.paused = false;
        return;
    }

    clearTransitionState(target);

    Animation& a = m_activeAnimations[target];
    a = it->second;           // copie du modele
    a.reset();
    a.instanceId = ++m_nextInstanceId;
    a.onceCallback = nullptr;
    a.tintApplied = false;
    a.blendWeight = 1.f;

    // Les callbacks peuvent rappeler play()/stop() : on travaille sur des copies
    const unsigned id = a.instanceId;
    const std::string animName = name;
    auto onStart = a.onStart;
    if (onStart) onStart();
    if (m_onAnimationStart) m_onAnimationStart(animName);

    auto f = m_activeAnimations.find(target);
    if (f != m_activeAnimations.end() && f->second.instanceId == id) {
        processFrameEvents(f->second, -1, f->second.currentFrame);   // evenements de la frame de depart
    }
}

void AnimationSystem::playLoop(const std::string& name, const std::string& target) {
    if (m_animations.find(name) == m_animations.end()) return;
    play(name, target);   // le modele n'est plus modifie (avant : repeat=true ecrit definitivement dans le modele)
    auto f = m_activeAnimations.find(target);
    if (f != m_activeAnimations.end() && f->second.name == name) f->second.repeat = true;
}

void AnimationSystem::playOnce(const std::string& name, std::function<void()> onComplete, const std::string& target) {
    if (m_animations.find(name) == m_animations.end()) return;
    play(name, target);
    auto f = m_activeAnimations.find(target);
    if (f != m_activeAnimations.end() && f->second.name == name) {
        f->second.repeat = false;
        f->second.onceCallback = onComplete;   // avant : ecrasait le onComplete de l'animation
    }
}

void AnimationSystem::stop(const std::string& target) {
    auto it = m_activeAnimations.find(target);
    if (it == m_activeAnimations.end()) {
        clearQueue(target);
        return;
    }
    it->second.playing = false;
    it->second.onceCallback = nullptr;
    clearQueue(target);

    // Dans un callback d'update() l'entree en cours ne doit pas etre detruite : on differe,
    // et on n'efface que si personne n'a relance une animation entre-temps.
    const unsigned id = it->second.instanceId;
    runOrDefer([this, target, id]() {
        auto i = m_activeAnimations.find(target);
        if (i != m_activeAnimations.end() && i->second.instanceId == id) stopNow(target);
    });
}

void AnimationSystem::pause(const std::string& target) {
    auto it = m_activeAnimations.find(target);
    if (it != m_activeAnimations.end()) {
        it->second.paused = true;
    }
}

void AnimationSystem::resume(const std::string& target) {
    auto it = m_activeAnimations.find(target);
    if (it != m_activeAnimations.end()) {
        it->second.paused = false;
    }
}

void AnimationSystem::restart(const std::string& target) {
    auto it = m_activeAnimations.find(target);
    if (it == m_activeAnimations.end()) return;

    it->second.reset();
    it->second.playing = true;
    it->second.paused = false;
    it->second.instanceId = ++m_nextInstanceId;
    it->second.tintApplied = false;

    const unsigned id = it->second.instanceId;
    const std::string animName = it->second.name;
    auto onStart = it->second.onStart;
    if (onStart) onStart();
    if (m_onAnimationStart) m_onAnimationStart(animName);

    auto f = m_activeAnimations.find(target);
    if (f != m_activeAnimations.end() && f->second.instanceId == id) {
        processFrameEvents(f->second, -1, f->second.currentFrame);
    }
}

void AnimationSystem::setFrame(int frame, const std::string& target) {
    auto it = m_activeAnimations.find(target);
    if (it != m_activeAnimations.end() && frame >= 0 && frame < it->second.frameCount) {
        int oldFrame = it->second.currentFrame;
        it->second.currentFrame = frame;
        it->second.elapsed = 0.f;

        processFrameEvents(it->second, oldFrame, frame);

        if (it->second.onFrameChange) {
            it->second.onFrameChange(frame);
        }
        if (m_onFrameChange) {
            m_onFrameChange(it->second.name, frame);
        }
    }
}

int AnimationSystem::getCurrentFrame(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    return it != m_activeAnimations.end() ? it->second.currentFrame : -1;
}

void AnimationSystem::setSpeed(const std::string& name, float speed) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.speed = std::max(0.1f, speed);
    }
    // Update existing instances too
    for (auto& pair : m_activeAnimations) {
        if (pair.second.name == name) {
            pair.second.speed = std::max(0.1f, speed);
        }
    }
}

float AnimationSystem::getSpeed(const std::string& name) const {
    auto it = m_animations.find(name);
    return (it != m_animations.end()) ? it->second.speed : 1.f;
}

void AnimationSystem::setDirection(const std::string& name, AnimationDirection direction) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.direction = direction;
        if (direction == AnimationDirection::Backward) {
            it->second.currentFrame = it->second.frameCount - 1;
        }
    }
    for (auto& pair : m_activeAnimations) {
        if (pair.second.name == name) {
            pair.second.direction = direction;
            if (direction == AnimationDirection::Backward) {
                pair.second.currentFrame = pair.second.frameCount - 1;
            }
        }
    }
}

AnimationDirection AnimationSystem::getDirection(const std::string& name) const {
    auto it = m_animations.find(name);
    return (it != m_animations.end()) ? it->second.direction : AnimationDirection::Forward;
}

void AnimationSystem::setGlobalSpeed(float speed) {
    m_globalSpeed = std::max(0.f, speed);
}

float AnimationSystem::getGlobalSpeed() const {
    return m_globalSpeed;
}

void AnimationSystem::setTimeScale(float scale) {
    m_globalSpeed = scale;
}

float AnimationSystem::getTimeScale() const {
    return m_globalSpeed;
}

void AnimationSystem::setTint(const std::string& name, const sf::Color& color) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.tintColor = color;
    }
    for (auto& pair : m_activeAnimations) {
        if (pair.second.name == name) {
            pair.second.tintColor = color;
        }
    }
}

void AnimationSystem::setShake(const std::string& name, const sf::Vector2f& intensity, int frames) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.shakeIntensity = intensity;
        it->second.shakeFrames = frames;
        it->second.currentShakeFrame = 0;
    }
    for (auto& pair : m_activeAnimations) {
        if (pair.second.name == name) {
            pair.second.shakeIntensity = intensity;
            pair.second.shakeFrames = frames;
            pair.second.currentShakeFrame = 0;
        }
    }
}

void AnimationSystem::setGlow(const std::string& name, bool enable, float intensity) {
    auto it = m_animations.find(name);
    if (it != m_animations.end()) {
        it->second.enableGlow = enable;
        it->second.glowIntensity = intensity;
    }
    for (auto& pair : m_activeAnimations) {
        if (pair.second.name == name) {
            pair.second.enableGlow = enable;
            pair.second.glowIntensity = intensity;
        }
    }
}

#ifdef WINENGINE_ENABLE_SPINE
// =========================================================
// SPINE
// =========================================================

SpineSkeleton::SpineSkeleton() = default;
SpineSkeleton::~SpineSkeleton() = default;

bool SpineSkeleton::load(const std::string& atlasPath, const std::string& skeletonPath) {
    m_textureLoader = std::make_unique<SpineTextureLoader>();
    m_atlas = std::make_unique<spine::Atlas>(atlasPath.c_str(), m_textureLoader.get());
    if (!m_atlas) return false;

    spine::SkeletonJson json(m_atlas.get());
    spine::SkeletonData* skeletonData = json.readSkeletonDataFile(skeletonPath.c_str());
    if (!skeletonData) return false;

    m_skeleton = std::make_unique<spine::Skeleton>(skeletonData);
    m_animationState = std::make_unique<spine::AnimationState>(new spine::AnimationStateData(skeletonData));
    m_renderer = std::make_unique<spine::SkeletonRenderer>();

    return true;
}

void SpineSkeleton::unload() {
    m_skeleton.reset();
    m_animationState.reset();
    m_renderer.reset();
    m_atlas.reset();
    m_textureLoader.reset();
}

bool SpineSkeleton::isLoaded() const {
    return m_skeleton != nullptr;
}

void SpineSkeleton::setAnimation(int track, const std::string& name, bool loop, float /*delay*/) {
    if (!m_animationState) return;
    m_animationState->setAnimation((size_t)track, name.c_str(), loop);
}

void SpineSkeleton::addAnimation(int track, const std::string& name, bool loop, float delay) {
    if (!m_animationState) return;
    m_animationState->addAnimation((size_t)track, name.c_str(), loop, delay);
}

void SpineSkeleton::setEmptyAnimation(int track, float mixDuration) {
    if (!m_animationState) return;
    m_animationState->setEmptyAnimation((size_t)track, mixDuration);
}

void SpineSkeleton::setSkin(const std::string& skinName) {
    if (!m_skeleton) return;
    m_skeleton->setSkin(skinName.c_str());
}

void SpineSkeleton::setAttachment(const std::string& slotName, const std::string& attachmentName) {
    if (!m_skeleton) return;
    m_skeleton->setAttachment(slotName.c_str(), attachmentName.c_str());
}

void SpineSkeleton::setMix(const std::string& from, const std::string& to, float duration) {
    if (!m_animationState || !m_animationState->getData()) return;
    m_animationState->getData()->setMix(from.c_str(), to.c_str(), duration);
}

void SpineSkeleton::setTimeScale(float scale) {
    if (!m_animationState) return;
    m_animationState->setTimeScale(scale);
}

float SpineSkeleton::getTimeScale() const {
    return m_animationState ? m_animationState->getTimeScale() : 1.f;
}

void SpineSkeleton::setTrackTime(int track, float time) {
    if (!m_animationState) return;
    spine::TrackEntry* entry = m_animationState->getCurrent((size_t)track);
    if (entry) entry->setTrackTime(time);
}

float SpineSkeleton::getTrackTime(int track) const {
    if (!m_animationState) return 0.f;
    spine::TrackEntry* entry = m_animationState->getCurrent((size_t)track);
    return entry ? entry->getTrackTime() : 0.f;
}

std::string SpineSkeleton::getCurrentAnimation(int track) const {
    if (!m_animationState) return "";
    spine::TrackEntry* entry = m_animationState->getCurrent((size_t)track);
    if (entry && entry->getAnimation()) {
        return std::string(entry->getAnimation()->getName().buffer());
    }
    return "";
}

bool SpineSkeleton::isAnimationComplete(int track) const {
    if (!m_animationState) return true;
    spine::TrackEntry* entry = m_animationState->getCurrent((size_t)track);
    if (entry && entry->getAnimation()) {
        return entry->getTrackTime() >= entry->getAnimation()->getDuration();
    }
    return true;
}

float SpineSkeleton::getAnimationProgress(int track) const {
    if (!m_animationState) return 0.f;
    spine::TrackEntry* entry = m_animationState->getCurrent((size_t)track);
    if (entry && entry->getAnimation() && entry->getAnimation()->getDuration() > 0) {
        return entry->getTrackTime() / entry->getAnimation()->getDuration();
    }
    return 0.f;
}

spine::Bone* SpineSkeleton::findBone(const std::string& name) {
    if (!m_skeleton) return nullptr;
    return m_skeleton->findBone(name.c_str());
}

spine::Slot* SpineSkeleton::findSlot(const std::string& name) {
    if (!m_skeleton) return nullptr;
    return m_skeleton->findSlot(name.c_str());
}

sf::Vector2f SpineSkeleton::getBoneWorldPosition(const std::string& boneName) {
    if (!m_skeleton) return {0,0};
    spine::Bone* bone = m_skeleton->findBone(boneName.c_str());
    if (bone) {
        return { bone->getWorldX(), bone->getWorldY() };
    }
    return {0,0};
}

float SpineSkeleton::getBoneWorldRotation(const std::string& boneName) {
    if (!m_skeleton) return 0.f;
    spine::Bone* bone = m_skeleton->findBone(boneName.c_str());
    if (bone) {
        return bone->getWorldRotationX();
    }
    return 0.f;
}

void SpineSkeleton::updateVertexArray() {
    if (!m_renderer || !m_skeleton) return;

    spine::SkeletonRenderer* renderer = m_renderer.get();
    spine::RenderCommand* cmd = renderer->render(*m_skeleton);

    m_vertexArray.clear();

    while (cmd) {
        if (cmd->numVertices > 0 && cmd->texture) {
            sf::Texture* tex = static_cast<sf::Texture*>(cmd->texture);
            if (tex && tex->getSize().x > 0) {
                for (int i = 0; i < cmd->numVertices; ++i) {
                    float x = cmd->positions[i*2];
                    float y = cmd->positions[i*2+1];
                    float u = cmd->uvs[i*2];
                    float v = cmd->uvs[i*2+1];
                    uint32_t color = cmd->colors[i];

                    uint8_t r = (color >> 0) & 0xFF;
                    uint8_t g = (color >> 8) & 0xFF;
                    uint8_t b = (color >> 16) & 0xFF;
                    uint8_t a = (color >> 24) & 0xFF;

                    m_vertexArray.append(sf::Vertex{{x, y}, sf::Color(r, g, b, a), {u, v}});
                }
                m_renderStates.texture = tex;
            }
        }
        cmd = cmd->next;
    }
}

void SpineSkeleton::update(float dt) {
    if (!m_animationState || !m_skeleton) return;
    m_animationState->update(dt);
    m_animationState->apply(*m_skeleton);
    m_skeleton->updateWorldTransform(spine::Physics_Update);
    updateVertexArray();
}

void SpineSkeleton::render(sf::RenderWindow& window) {
    if (m_vertexArray.getVertexCount() == 0) return;

    sf::Transform transform;
    transform.translate(m_position);
    transform.rotate(sf::degrees(m_rotation));
    transform.scale({m_flipX ? -m_scale.x : m_scale.x, m_flipY ? -m_scale.y : m_scale.y});

    m_renderStates.transform = transform;
    window.draw(m_vertexArray, m_renderStates);
}

bool AnimationSystem::loadSpine(const std::string& name, const std::string& atlasPath, const std::string& skeletonPath) {
    auto spine = std::make_unique<SpineSkeleton>();
    if (!spine->load(atlasPath, skeletonPath)) {
        WIN_LOG_ERROR("Failed to load Spine skeleton: " + name);
        return false;
    }
    m_spineSkeletons[name] = std::move(spine);
    WIN_LOG_INFO("Loaded Spine skeleton: " + name);
    return true;
}

void AnimationSystem::unloadSpine(const std::string& name) {
    m_spineSkeletons.erase(name);
    if (m_activeSpine == name) {
        m_activeSpine.clear();
    }
}

bool AnimationSystem::hasSpine(const std::string& name) const {
    return m_spineSkeletons.find(name) != m_spineSkeletons.end();
}

SpineSkeleton& AnimationSystem::getSpine(const std::string& name) {
    return *m_spineSkeletons.at(name);
}

void AnimationSystem::setActiveSpine(const std::string& name) {
    if (m_spineSkeletons.find(name) != m_spineSkeletons.end()) {
        m_activeSpine = name;
    }
}

SpineSkeleton* AnimationSystem::getActiveSpine() {
    if (!m_activeSpine.empty() && m_spineSkeletons.count(m_activeSpine)) {
        return m_spineSkeletons[m_activeSpine].get();
    }
    return nullptr;
}

void AnimationSystem::playSpineAnimation(const std::string& animName, bool loop, int track) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setAnimation(track, animName, loop);
    }
}

void AnimationSystem::addSpineAnimation(const std::string& animName, bool loop, float delay, int track) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->addAnimation(track, animName, loop, delay);
    }
}

void AnimationSystem::setSpineSkin(const std::string& skinName) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setSkin(skinName);
    }
}

void AnimationSystem::setSpineAttachment(const std::string& slotName, const std::string& attachmentName) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setAttachment(slotName, attachmentName);
    }
}

void AnimationSystem::setSpineMix(const std::string& from, const std::string& to, float duration) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setMix(from, to, duration);
    }
}

void AnimationSystem::setSpineTimeScale(float scale) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setTimeScale(scale);
    }
}

void AnimationSystem::setSpinePosition(const sf::Vector2f& pos) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setPosition(pos);
    }
}

void AnimationSystem::setSpineScale(const sf::Vector2f& scale) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setScale(scale.x, scale.y);
    }
}

void AnimationSystem::setSpineRotation(float angle) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setRotation(angle);
    }
}

void AnimationSystem::setSpineFlip(bool flipX, bool flipY) {
    auto* spine = getActiveSpine();
    if (spine) {
        spine->setFlip(flipX, flipY);
    }
}

// =========================================================
// SPINE TEXTURE LOADER
// =========================================================

void SpineTextureLoader::setCustomLoader(std::function<sf::Texture*(const std::string&)> loader) {
    m_customLoader = loader;
}

void SpineTextureLoader::load(spine::AtlasPage& page, const spine::String& path) {
    std::string pathStr = path.buffer();
    sf::Texture* texture = nullptr;

    if (m_customLoader) {
        texture = m_customLoader(pathStr);
    }

    if (!texture) {
        auto tex = std::make_unique<sf::Texture>();
        if (tex->loadFromFile(pathStr)) {
            texture = tex.get();
            m_textures[pathStr] = std::move(tex);
        }
    }

    if (texture) {
        page.texture = texture;
        page.width = texture->getSize().x;
        page.height = texture->getSize().y;
    }
}

void SpineTextureLoader::unload(void* texture) {
    (void)texture;
}
#endif

// =========================================================
// UPDATE & RENDER MULTI-ENTIT�S
// =========================================================

void AnimationSystem::processMarkers(Animation& anim, float oldTime, float newTime) {
    if (anim.markers.empty() || newTime <= oldTime) return;

    // Les marqueurs sont relatifs a UN cycle : sur une animation qui boucle, on travaille modulo la duree
    // (avant : temps cumule, les marqueurs ne se declenchaient qu'a la premiere boucle).
    const float total = anim.getTotalDuration();
    float a = oldTime, b = newTime;
    bool wrapped = false;
    if (anim.repeat && total > 0.0001f) {
        wrapped = std::floor(newTime / total) > std::floor(oldTime / total);
        a = std::fmod(oldTime, total);
        b = std::fmod(newTime, total);
    }

    std::vector<AnimationMarker> fired;   // copie : les callbacks peuvent modifier l'animation
    for (const auto& marker : anim.markers) {
        bool crossed;
        if (wrapped) crossed = marker.time > a || marker.time <= b;
        else crossed = (marker.time > a && marker.time <= b) || (oldTime == 0.f && marker.time == 0.f);
        if (crossed) fired.push_back(marker);
    }

    auto onMarker = anim.onMarker;
    const std::string animName = anim.name;
    for (const auto& marker : fired) {
        if (onMarker) onMarker(marker);
        if (m_onMarker) m_onMarker(animName, marker);
    }
}

void AnimationSystem::updateAnimation(Animation& anim, float dt, const std::string& target) {
    if (anim.paused || dt <= 0.f) return;

    const unsigned id = anim.instanceId;
    const float rate = anim.speed * anim.timeScale;

    if (!anim.delayedActions.empty() && rate > 0.f) {
        std::vector<std::function<void()>> due;
        for (auto it = anim.delayedActions.begin(); it != anim.delayedActions.end(); ) {
            it->first -= dt * rate;
            if (it->first <= 0.f) { due.push_back(std::move(it->second)); it = anim.delayedActions.erase(it); }
            else ++it;
        }
        for (auto& a : due) a();
        if (anim.instanceId != id) return;
    }

    if (!anim.playing || anim.finished) return;
    if (rate <= 0.f) return;

    // Tous les callbacks utilisateur peuvent appeler play()/stop()/removeAnimation() : on les appelle sur des copies,
    // et on verifie ensuite par instanceId que l'animation est toujours la meme.
    auto fireComplete = [&]() {
        auto cb = anim.onComplete;
        auto once = anim.onceCallback;
        const std::string nm = anim.name;
        anim.onceCallback = nullptr;
        if (cb) cb();
        if (once) once();
        if (m_onAnimationComplete) m_onAnimationComplete(nm);
        processQueue(target);
    };

    if (anim.type == AnimationType::Procedural) {
        float total = anim.getTotalDuration();
        if (total <= 0.0001f) total = 1.f;
        const float old = anim.totalTime;
        anim.totalTime += dt * rate;
        processMarkers(anim, old, anim.totalTime);
        if (anim.instanceId != id) return;
        if (anim.totalTime >= total) {
            if (anim.repeat) {
                anim.totalTime = std::fmod(anim.totalTime, total);
                anim.loopCount++;
                auto cb = anim.onLoop;
                int n = anim.loopCount;
                if (cb) cb(n);
            } else {
                anim.totalTime = total;
                anim.finished = true;
                anim.playing = false;
                fireComplete();
            }
        }
        return;
    }

    if (anim.frameCount <= 0) return;

    const float oldTime = anim.totalTime;
    anim.elapsed += dt;
    anim.totalTime += dt * rate;
    processMarkers(anim, oldTime, anim.totalTime);
    if (anim.instanceId != id) return;

    int guard = 0;
    while (!anim.finished && guard++ < 4096) {
        // Recalcule a chaque frame (durees personnalisees) ; getCurrentFrameTime() integre deja speed
        float frameTime = anim.getCurrentFrameTime() / anim.timeScale;
        if (frameTime <= 0.0001f) frameTime = 1.f / 60.f;
        if (anim.elapsed < frameTime) break;
        anim.elapsed -= frameTime;

        const int oldFrame = anim.currentFrame;
        bool looped = false, done = false;

        switch (anim.direction) {
            case AnimationDirection::Forward:
                anim.currentFrame++;
                if (anim.currentFrame >= anim.frameCount) {
                    if (anim.repeat) { anim.currentFrame = 0; looped = true; }
                    else { anim.currentFrame = anim.frameCount - 1; done = true; }
                }
                break;
            case AnimationDirection::Backward:
                anim.currentFrame--;
                if (anim.currentFrame < 0) {
                    if (anim.repeat) { anim.currentFrame = anim.frameCount - 1; looped = true; }
                    else { anim.currentFrame = 0; done = true; }
                }
                break;
            case AnimationDirection::PingPong:
                if (anim.frameCount <= 1) {
                    anim.currentFrame = 0;
                    if (anim.repeat) looped = true; else done = true;
                    break;
                }
                anim.currentFrame += anim.pingPongDir;
                if (anim.currentFrame >= anim.frameCount) {
                    anim.currentFrame = anim.frameCount - 2;
                    anim.pingPongDir = -1;
                } else if (anim.currentFrame < 0) {
                    if (anim.repeat) { anim.currentFrame = 1; anim.pingPongDir = 1; looped = true; }
                    else { anim.currentFrame = 0; anim.pingPongDir = 1; done = true; }
                }
                break;
        }

        if (done) { anim.finished = true; anim.playing = false; }
        if (looped) {
            anim.loopCount++;
            for (auto& event : anim.frameEvents) {
                if (event.once) event.triggered = false;   // les evenements "once" se rearment a chaque boucle
            }
        }

        if (anim.currentFrame != oldFrame || looped) {
            processFrameEvents(anim, oldFrame, anim.currentFrame);
            if (anim.instanceId != id) return;
            if (anim.currentFrame != oldFrame) {
                auto cb = anim.onFrameChange;
                const int f = anim.currentFrame;
                const std::string nm = anim.name;
                if (cb) cb(f);
                if (m_onFrameChange) m_onFrameChange(nm, f);
                if (anim.instanceId != id) return;
            }
        }

        if (looped) {
            auto cb = anim.onLoop;
            const int n = anim.loopCount;
            if (cb) cb(n);
            if (anim.instanceId != id) return;
        }
        if (done) {
            fireComplete();
            return;
        }
    }
}

void AnimationSystem::processFrameEvents(Animation& anim, int oldFrame, int newFrame) {
    (void)oldFrame;
    struct Fire {
        std::function<void()> callback, custom;
        std::string sound, effect, eventName;
        float volume = 1.f, delay = 0.f;
    };
    std::vector<Fire> fires;
    for (auto& event : anim.frameEvents) {
        if (event.frameIndex != newFrame || event.triggered) continue;
        Fire f;
        f.callback = event.callback; f.sound = event.soundId; f.volume = event.soundVolume;
        f.effect = event.effectId; f.eventName = event.eventName; f.delay = event.delay;
        if (!event.eventName.empty()) {
            auto c = anim.customEvents.find(event.eventName);
            if (c != anim.customEvents.end()) f.custom = c->second;
        }
        if (event.once) event.triggered = true;
        fires.push_back(std::move(f));
    }
    if (!anim.soundId.empty() && anim.soundFrame == newFrame && (anim.loopSound || anim.loopCount == 0)) {
        Fire f; f.sound = anim.soundId; f.volume = anim.soundVolume;
        fires.push_back(std::move(f));
    }
    std::vector<std::string> particles;
    for (const auto& particle : anim.particleEvents)
        if (particle.first == newFrame) particles.push_back(particle.second);
    const std::string animName = anim.name;

    auto run = [this, animName](const Fire& f) {
        if (f.callback) f.callback();
        if (!f.sound.empty()) {
            if (m_onSoundEvent) m_onSoundEvent(f.sound, f.volume);
            else WIN_LOG_DEBUG("Play sound: " + f.sound + " volume: " + std::to_string(f.volume));
        }
        if (!f.effect.empty() && m_effectsEnabled) {
            if (m_onEffectEvent) m_onEffectEvent(f.effect);
            else WIN_LOG_DEBUG("Trigger effect: " + f.effect);
        }
        if (f.custom) f.custom();
        if (!f.eventName.empty() && m_onCustomEvent) m_onCustomEvent(animName, f.eventName);
    };

    std::vector<Fire> now;
    for (auto& f : fires) {
        if (f.delay > 0.f) anim.delayedActions.push_back({f.delay, [run, f]() { run(f); }});
        else now.push_back(std::move(f));
    }
    for (const auto& f : now) run(f);
    for (const auto& id : particles) {
        if (!m_effectsEnabled) break;
        if (m_onParticleEvent) m_onParticleEvent(id);
        else WIN_LOG_DEBUG("Trigger particle: " + id);
    }
}

void AnimationSystem::updateLayers(float dt) {
    for (auto& pair : m_layers) {
        auto& layer = pair.second;
        if (!layer.enabled) continue;

        float diff = layer.targetWeight - layer.currentWeight;
        if (std::abs(diff) > 0.1f) {
            float k = std::min(1.f, layer.blendSpeed * dt);   // avant : pouvait depasser la cible
            layer.currentWeight += diff * k;
            layer.currentWeight = std::clamp(layer.currentWeight, 0.f, 100.f);
        } else {
            layer.currentWeight = layer.targetWeight;
        }

        auto inst = m_layerInstances.find(layer.name);
        if (inst != m_layerInstances.end()) {
            m_layerTimers[layer.name] += dt;
            updateAnimation(inst->second, dt * layer.timeScale, "layer_" + layer.name);
        }
    }
}

void AnimationSystem::updateLayered(float dt, sf::Sprite& sprite) {
    {
        UpdateScope scope(*this);
        updateLayers(dt * m_globalSpeed);
    }
    for (const auto& name : m_layerOrder) {
        auto l = m_layers.find(name);
        auto inst = m_layerInstances.find(name);
        if (l == m_layers.end() || inst == m_layerInstances.end()) continue;
        if (!l->second.enabled || l->second.currentWeight <= 0.f) continue;
        applyFrame(inst->second, sprite);
    }
}

void AnimationSystem::update(float dt) {
    UpdateScope scope(*this);   // les stop()/removeAnimation()/clear() faits dans les callbacks sont executes a la sortie
    m_deltaTime = dt;
    float scaledDt = dt * m_globalSpeed;
    m_globalTime += scaledDt;

    updateTransitions(scaledDt);
    updateLayers(scaledDt);
    updateAllIK(scaledDt);
    updateStateMachine(scaledDt);

    std::vector<std::string> targets;
    targets.reserve(m_activeAnimations.size());
    for (const auto& pair : m_activeAnimations) {
        targets.push_back(pair.first);
    }
    for (const auto& tgt : targets) {
        auto it = m_activeAnimations.find(tgt);
        if (it != m_activeAnimations.end() && !it->second.paused && (it->second.playing || !it->second.delayedActions.empty())) {
            updateAnimation(it->second, scaledDt, tgt);
        }
    }

#ifdef WINENGINE_ENABLE_SPINE
    for (auto& pair : m_spineSkeletons) {
        pair.second->update(scaledDt);
    }
#endif
}

void AnimationSystem::setQuality(AnimationQuality quality) {
    m_quality = quality;
    switch (quality) {
        case AnimationQuality::Low:
            m_squashStretchEnabled = false;
            m_effectsEnabled = false;
            m_ikIterationsMultiplier = 0.5f;
            m_resolutionScale = 0.5f;
            break;
        case AnimationQuality::Medium:
            m_squashStretchEnabled = true;
            m_effectsEnabled = true;
            m_ikIterationsMultiplier = 0.75f;
            m_resolutionScale = 0.75f;
            break;
        case AnimationQuality::High:
            m_squashStretchEnabled = true;
            m_effectsEnabled = true;
            m_ikIterationsMultiplier = 1.0f;
            m_resolutionScale = 1.0f;
            break;
        case AnimationQuality::Ultra:
            m_squashStretchEnabled = true;
            m_effectsEnabled = true;
            m_ikIterationsMultiplier = 1.5f;
            m_resolutionScale = 1.0f;
            break;
    }
}

void AnimationSystem::setResolutionScale(float scale) {
    m_resolutionScale = std::clamp(scale, 0.25f, 2.0f);
}

void AnimationSystem::setIKIterationsMultiplier(float mult) {
    m_ikIterationsMultiplier = std::clamp(mult, 0.1f, 4.0f);
}

void AnimationSystem::update(float dt, sf::Sprite& sprite, const std::string& target) {
    if (dt > 0.f) {
        UpdateScope scope(*this);
        m_deltaTime = dt;
        float scaledDt = dt * m_globalSpeed;
        updateTransitionFor(target, scaledDt);   // avant : les transitions n'avancaient jamais en mode par cible
        auto animIt = m_activeAnimations.find(target);
        if (animIt != m_activeAnimations.end() && !animIt->second.paused && (animIt->second.playing || !animIt->second.delayedActions.empty())) {
            updateAnimation(animIt->second, scaledDt, target);
        }
    }
    applyToSprite(sprite, target);
}

void AnimationSystem::applyFrame(Animation& anim, sf::Sprite& sprite) {
    switch (anim.type) {
        case AnimationType::Spritesheet:
            if (anim.texture) sprite.setTexture(*anim.texture);
            if (!anim.frameRects.empty()) {   // spritesheet decoupee (cutter) : un rectangle par frame
                int f = std::clamp(anim.currentFrame, 0, (int)anim.frameRects.size() - 1);
                sprite.setTextureRect(anim.frameRects[f]);
            } else {
                sprite.setTextureRect(sf::IntRect({anim.currentFrame * anim.frameWidth, anim.row * anim.frameHeight},
                                                  {anim.frameWidth, anim.frameHeight}));
            }
            break;
        case AnimationType::Frames:
            if (anim.currentFrame >= 0 && anim.currentFrame < (int)anim.frames.size() && anim.frames[anim.currentFrame]) {
                sprite.setTexture(*anim.frames[anim.currentFrame], true);
            } else if (m_textureProvider && anim.currentFrame >= 0 && anim.currentFrame < (int)anim.frameTextureIds.size()) {
                // addFramesWithIds : avant, ces animations ne s'affichaient jamais
                if (sf::Texture* tex = m_textureProvider(anim.frameTextureIds[anim.currentFrame])) sprite.setTexture(*tex, true);
            }
            break;
        case AnimationType::Procedural:
            if (anim.proceduralFunc) {
                float total = anim.getTotalDuration();
                if (total <= 0.0001f) total = 1.f;
                anim.proceduralFunc(anim.totalTime, std::min(1.f, anim.totalTime / total), sprite);
            }
            break;
        default:
            break;
    }
}

void AnimationSystem::applyToSprite(sf::Sprite& sprite, const std::string& target) {
    auto it = m_activeAnimations.find(target);
    if (it != m_activeAnimations.end()) {
        auto& anim = it->second;
        applyFrame(anim, sprite);
        applyShake(anim, sprite);
        applyTint(anim, sprite);
    }
}

void AnimationSystem::applyShake(Animation& anim, sf::Sprite& sprite) {
    sprite.move(-anim.lastShakeOffset);
    anim.lastShakeOffset = {0.f, 0.f};

    if (!m_effectsEnabled || anim.shakeFrames <= 0) {
        anim.shakeFrames = 0;
        anim.currentShakeFrame = 0;
        return;
    }

    if (anim.currentShakeFrame < anim.shakeFrames) {
        float decay = 1.f - (float)anim.currentShakeFrame / anim.shakeFrames;
        float intensityX = anim.shakeIntensity.x * decay;
        float intensityY = anim.shakeIntensity.y * decay;
        float offsetX = (rand() % 200 - 100) / 100.f * intensityX;
        float offsetY = (rand() % 200 - 100) / 100.f * intensityY;

        anim.lastShakeOffset = {offsetX, offsetY};
        sprite.move(anim.lastShakeOffset);

        anim.currentShakeFrame++;
    } else {
        anim.shakeFrames = 0;
        anim.currentShakeFrame = 0;
    }
}

void AnimationSystem::applyTint(Animation& anim, sf::Sprite& sprite) {
    // Ne touche a la couleur du sprite que si une teinte est (ou vient d'etre) utilisee
    // (avant : ecrasait chaque frame la couleur/l'alpha choisis par l'utilisateur).
    if (!m_effectsEnabled || anim.tintColor == sf::Color::White) {
        if (anim.tintApplied) {
            sprite.setColor(sf::Color::White);
            anim.tintApplied = false;
        }
        return;
    }
    sprite.setColor(anim.tintColor);
    anim.tintApplied = true;
}

#ifdef WINENGINE_ENABLE_SPINE
void AnimationSystem::renderSpine(sf::RenderWindow& window) {
    for (auto& pair : m_spineSkeletons) {
        pair.second->render(window);
    }
}
#endif

// =========================================================
// �TAT
// =========================================================

const std::string& AnimationSystem::getCurrent(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    if (it != m_activeAnimations.end()) {
        return it->second.name;
    }
    static const std::string empty = "";
    return empty;
}

bool AnimationSystem::isPlaying(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    return it != m_activeAnimations.end() && it->second.playing && !it->second.paused;
}

bool AnimationSystem::isPaused(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    return it != m_activeAnimations.end() && it->second.paused;
}

bool AnimationSystem::isFinished(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    return it != m_activeAnimations.end() && it->second.finished;
}

float AnimationSystem::getProgress(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    return it == m_activeAnimations.end() ? 0.f : it->second.getProgress();
}

float AnimationSystem::getRemainingTime(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    if (it == m_activeAnimations.end() || it->second.finished) return 0.f;
    const float rate = std::max(0.0001f, it->second.speed * it->second.timeScale);
    return it->second.getTotalDuration() * (1.f - it->second.getProgress()) / rate;
}

int AnimationSystem::getLoopCount(const std::string& target) const {
    auto it = m_activeAnimations.find(target);
    return it != m_activeAnimations.end() ? it->second.loopCount : 0;
}

// =========================================================
// S�RIALISATION JSON
// =========================================================

bool AnimationSystem::loadFromJsonFile(const std::string& filePath) {
    try {
        std::ifstream file(filePath);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        return fromJson(j);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to load animations JSON: " + std::string(e.what()));
        return false;
    }
}

bool AnimationSystem::saveToJsonFile(const std::string& filePath) {
    try {
        std::ofstream file(filePath);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to save animations JSON: " + std::string(e.what()));
        return false;
    }
}

nlohmann::json AnimationSystem::toJson() const {
    nlohmann::json j;

    for (const auto& pair : m_animations) {
        j["animations"][pair.first] = pair.second.toJson();
    }

    j["globalSpeed"] = m_globalSpeed;

    for (const auto& layer : m_layers) {
        j["layers"][layer.first] = layer.second.toJson();
    }
    j["layerOrder"] = m_layerOrder;

    for (const auto& chain : m_ikChains) {
        j["ikChains"][chain.first] = chain.second.toJson();
    }

    // avant : transitions et machines d'etat n'etaient pas sauvegardees
    for (const auto& tr : m_transitions) {
        j["transitions"].push_back(tr.second.toJson());
    }
    for (const auto& sm : m_stateMachines) {
        j["stateMachines"][sm.first] = sm.second.toJson();
    }
    j["activeStateMachine"] = m_activeStateMachine;

    return j;
}

bool AnimationSystem::fromJson(const nlohmann::json& j) {
    try {
        if (j.contains("animations")) {
            for (const auto& [name, animJson] : j["animations"].items()) {
                Animation anim;
                anim.fromJson(animJson);
                if (anim.name.empty()) anim.name = name;
                // la texture d'un spritesheet est rechargee depuis son chemin (cache partage)
                if (anim.type == AnimationType::Spritesheet && !anim.texturePath.empty() && !anim.texture) {
                    anim.texture = loadTextureCached(anim.texturePath);
                }
                m_animations[name] = anim;
            }
        }

        m_globalSpeed = j.value("globalSpeed", 1.f);

        if (j.contains("layers")) {
            for (const auto& [name, layerJson] : j["layers"].items()) {
                AnimationLayer layer;
                layer.fromJson(layerJson);
                m_layers[name] = layer;
                if (std::find(m_layerOrder.begin(), m_layerOrder.end(), name) == m_layerOrder.end())
                    m_layerOrder.push_back(name);
            }
        }
        if (j.contains("layerOrder") && j["layerOrder"].is_array()) {
            std::vector<std::string> order;
            for (const auto& n : j["layerOrder"]) {
                std::string s = n.get<std::string>();
                if (m_layers.count(s) && std::find(order.begin(), order.end(), s) == order.end()) order.push_back(s);
            }
            for (const auto& n : m_layerOrder)
                if (std::find(order.begin(), order.end(), n) == order.end()) order.push_back(n);
            m_layerOrder = order;
        }

        if (j.contains("ikChains")) {
            for (const auto& [name, chainJson] : j["ikChains"].items()) {
                IKChain2D chain;
                chain.fromJson(chainJson);
                chain.name = name;

                // reconstruit les os (le systeme en possede le stockage) : avant, les chaines revenaient vides
                std::vector<std::unique_ptr<IKBone2D>> storage;
                IKBone2D* prev = nullptr;
                if (chainJson.contains("bones")) {
                    for (const auto& bj : chainJson["bones"]) {
                        auto bone = std::make_unique<IKBone2D>();
                        bone->fromJson(bj);
                        bone->parent = prev;
                        if (prev) prev->children.push_back(bone.get());
                        chain.bones.push_back(bone.get());
                        prev = bone.get();
                        storage.push_back(std::move(bone));
                    }
                }
                m_ikBonesStorage[name] = std::move(storage);
                m_ikChains[name] = chain;
            }
        }

        if (j.contains("transitions")) {
            for (const auto& trj : j["transitions"]) {
                AnimationTransition tr;
                tr.fromJson(trj);
                addTransition(tr);
            }
        }
        if (j.contains("stateMachines")) {
            for (const auto& [name, smj] : j["stateMachines"].items()) {
                AnimationStateMachine sm;
                sm.fromJson(smj);
                if (sm.name.empty()) sm.name = name;
                m_stateMachines[name] = sm;
            }
        }
        std::string active = j.value("activeStateMachine", "");
        if (!active.empty() && m_stateMachines.count(active)) m_activeStateMachine = active;

        return true;
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to parse animations JSON: " + std::string(e.what()));
        return false;
    }
}

std::string AnimationSystem::exportToJsonString() const {
    return toJson().dump(4);
}

bool AnimationSystem::importFromJsonString(const std::string& jsonString) {
    try {
        nlohmann::json j = nlohmann::json::parse(jsonString);
        return fromJson(j);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Failed to import animations JSON: " + std::string(e.what()));
        return false;
    }
}

// =========================================================
// S�RIALISATION INI
// =========================================================

void AnimationSystem::toIni(CSimpleIniA& ini, const std::string& section) const {
    int idx = 0;
    for (const auto& pair : m_animations) {
        std::string animSection = section + "_anim_" + std::to_string(idx);
        ini.SetValue(animSection.c_str(), "name", pair.first.c_str());
        ini.SetLongValue(animSection.c_str(), "type", static_cast<int>(pair.second.type));
        ini.SetLongValue(animSection.c_str(), "frameCount", pair.second.frameCount);
        ini.SetDoubleValue(animSection.c_str(), "frameTime", pair.second.frameTime);
        ini.SetBoolValue(animSection.c_str(), "repeat", pair.second.repeat);
        ini.SetDoubleValue(animSection.c_str(), "speed", pair.second.speed);
        ini.SetLongValue(animSection.c_str(), "frameWidth", pair.second.frameWidth);
        ini.SetLongValue(animSection.c_str(), "frameHeight", pair.second.frameHeight);
        ini.SetLongValue(animSection.c_str(), "row", pair.second.row);
        ini.SetLongValue(animSection.c_str(), "direction", static_cast<int>(pair.second.direction));
        ini.SetValue(animSection.c_str(), "texturePath", pair.second.texturePath.c_str());
        idx++;
    }

    ini.SetDoubleValue(section.c_str(), "globalSpeed", m_globalSpeed);
}

bool AnimationSystem::fromIni(CSimpleIniA& ini, const std::string& section) {
    m_animations.clear();

    int idx = 0;
    while (true) {
        std::string animSection = section + "_anim_" + std::to_string(idx);
        const char* name = ini.GetValue(animSection.c_str(), "name", nullptr);
        if (!name) break;

        Animation anim;
        anim.name = name;
        anim.type = static_cast<AnimationType>(ini.GetLongValue(animSection.c_str(), "type", 0));
        anim.frameCount = static_cast<int>(ini.GetLongValue(animSection.c_str(), "frameCount", 0));
        anim.frameTime = static_cast<float>(ini.GetDoubleValue(animSection.c_str(), "frameTime", 0.1f));
        anim.repeat = ini.GetBoolValue(animSection.c_str(), "repeat", true);
        anim.speed = static_cast<float>(ini.GetDoubleValue(animSection.c_str(), "speed", 1.f));
        anim.frameWidth = static_cast<int>(ini.GetLongValue(animSection.c_str(), "frameWidth", 0));
        anim.frameHeight = static_cast<int>(ini.GetLongValue(animSection.c_str(), "frameHeight", 0));
        anim.row = static_cast<int>(ini.GetLongValue(animSection.c_str(), "row", 0));
        anim.direction = static_cast<AnimationDirection>(ini.GetLongValue(animSection.c_str(), "direction", 0));
        anim.texturePath = ini.GetValue(animSection.c_str(), "texturePath", "");
        if (anim.type == AnimationType::Spritesheet && !anim.texturePath.empty()) {
            anim.texture = loadTextureCached(anim.texturePath);
        }

        m_animations[anim.name] = anim;
        idx++;
    }

    m_globalSpeed = static_cast<float>(ini.GetDoubleValue(section.c_str(), "globalSpeed", 1.f));

    return true;
}

bool AnimationSystem::loadFromIniFile(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    if (ini.LoadFile(filePath.c_str()) < 0) return false;
    return fromIni(ini, "Animations");
}

bool AnimationSystem::saveToIniFile(const std::string& filePath) {
    CSimpleIniA ini;
    ini.SetUnicode();
    toIni(ini, "Animations");
    return ini.SaveFile(filePath.c_str()) >= 0;
}

// =========================================================
// S�RIALISATION BINAIRE
// =========================================================

bool AnimationSystem::saveToBinary(const std::string& filePath) {
    // Format : "WANI" + version(u32) + taille(u32) + donnees MessagePack du JSON complet (tous les champs sauvegardes)
    std::ofstream file(filePath, std::ios::binary);
    if (!file.is_open()) return false;

    const std::vector<std::uint8_t> data = nlohmann::json::to_msgpack(toJson());
    const char magic[4] = {'W', 'A', 'N', 'I'};
    const std::uint32_t version = 2;
    const std::uint32_t size = (std::uint32_t)data.size();
    file.write(magic, 4);
    file.write(reinterpret_cast<const char*>(&version), sizeof(version));
    file.write(reinterpret_cast<const char*>(&size), sizeof(size));
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    return file.good();
}

bool AnimationSystem::loadFromBinary(const std::string& filePath) {
    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return false;

    const std::streamoff fileSize = file.tellg();
    file.seekg(0);
    if (fileSize < 12) return false;

    char magic[4] = {};
    std::uint32_t version = 0, size = 0;
    file.read(magic, 4);
    file.read(reinterpret_cast<char*>(&version), sizeof(version));
    file.read(reinterpret_cast<char*>(&size), sizeof(size));
    // validation : un fichier corrompu ne doit pas declencher une allocation gigantesque
    if (std::string(magic, 4) != "WANI" || version != 2 || (std::streamoff)size != fileSize - 12) {
        WIN_LOG_ERROR("Animation binary invalide : " + filePath);
        return false;
    }

    std::vector<std::uint8_t> data(size);
    file.read(reinterpret_cast<char*>(data.data()), size);
    if (!file) return false;

    try {
        nlohmann::json j = nlohmann::json::from_msgpack(data);
        m_animations.clear();
        return fromJson(j);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Animation binary illisible : " + std::string(e.what()));
        return false;
    }
}

// =========================================================
// EXPORT PACK
// =========================================================

bool AnimationSystem::exportToPack(const std::string& filePath) {
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << toJson().dump(4);
    return file.good();
}

bool AnimationSystem::importFromPack(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) return false;

    try {   // avant : un JSON invalide faisait planter (exception non rattrapee)
        nlohmann::json pack;
        file >> pack;
        return fromJson(pack);
    } catch (const std::exception& e) {
        WIN_LOG_ERROR("Animation pack illisible : " + std::string(e.what()));
        return false;
    }
}

// =========================================================
// LUA BINDINGS
// =========================================================

void AnimationSystem::bindToLua(sol::state& lua) {
    lua.new_enum<AnimationType>("AnimationType", {
        {"Spritesheet", AnimationType::Spritesheet},
        {"Frames", AnimationType::Frames},
#ifdef WINENGINE_ENABLE_SPINE
        {"Spine", AnimationType::Spine},
#endif
        {"Procedural", AnimationType::Procedural}
    });

    lua.new_enum<AnimationTransitionType>("TransitionType", {
        {"CrossFade", AnimationTransitionType::CrossFade},
        {"Cut", AnimationTransitionType::Cut},
        {"Blend", AnimationTransitionType::Blend},
        {"Smooth", AnimationTransitionType::Smooth}
    });

    lua.new_enum<AnimationDirection>("AnimationDirection", {
        {"Forward", AnimationDirection::Forward},
        {"Backward", AnimationDirection::Backward},
        {"PingPong", AnimationDirection::PingPong}
    });

    // Le parametre "target" est optionnel cote Lua (avant : obligatoire, sol2 ne gere pas les valeurs par defaut C++)
    using OptStr = sol::optional<std::string>;
    auto tgt = [](const OptStr& s) { return s ? *s : std::string("default"); };

    lua.new_usertype<AnimationSystem>("AnimationSystem",
        "addSpritesheet", sol::resolve<void(const std::string&, int, int, int, float, int, bool, AnimationDirection)>(&AnimationSystem::addSpritesheet),
        "addFrames", sol::resolve<void(const std::string&, std::vector<sf::Texture*>, float, bool, AnimationDirection)>(&AnimationSystem::addFrames),
        "play", [tgt](AnimationSystem& s, const std::string& n, OptStr t) { s.play(n, tgt(t)); },
        "playLoop", [tgt](AnimationSystem& s, const std::string& n, OptStr t) { s.playLoop(n, tgt(t)); },
        "playOnce", [tgt](AnimationSystem& s, const std::string& n, sol::optional<sol::function> cb, OptStr t) {
            std::function<void()> f;
            if (cb) { sol::function fn = *cb; f = [fn]() { sol::protected_function pf = fn; pf(); }; }
            s.playOnce(n, f, tgt(t));
        },
        "stop", [tgt](AnimationSystem& s, OptStr t) { s.stop(tgt(t)); },
        "pause", [tgt](AnimationSystem& s, OptStr t) { s.pause(tgt(t)); },
        "resume", [tgt](AnimationSystem& s, OptStr t) { s.resume(tgt(t)); },
        "restart", [tgt](AnimationSystem& s, OptStr t) { s.restart(tgt(t)); },
        "setFrame", [tgt](AnimationSystem& s, int f, OptStr t) { s.setFrame(f, tgt(t)); },
        "getCurrentFrame", [tgt](AnimationSystem& s, OptStr t) { return s.getCurrentFrame(tgt(t)); },
        "setSpeed", &AnimationSystem::setSpeed,
        "setGlobalSpeed", &AnimationSystem::setGlobalSpeed,
        "getCurrent", [tgt](AnimationSystem& s, OptStr t) { return s.getCurrent(tgt(t)); },
        "isPlaying", [tgt](AnimationSystem& s, OptStr t) { return s.isPlaying(tgt(t)); },
        "isPaused", [tgt](AnimationSystem& s, OptStr t) { return s.isPaused(tgt(t)); },
        "isFinished", [tgt](AnimationSystem& s, OptStr t) { return s.isFinished(tgt(t)); },
        "getProgress", [tgt](AnimationSystem& s, OptStr t) { return s.getProgress(tgt(t)); },
        "addTransition", sol::resolve<void(const std::string&, const std::string&, AnimationTransitionType, float)>(&AnimationSystem::addTransition),
        "playWithTransition", [tgt](AnimationSystem& s, const std::string& n, float blend, OptStr t) { s.playWithTransition(n, blend, tgt(t)); },
        "queueAnimation", [tgt](AnimationSystem& s, const std::string& n, sol::optional<bool> loop, sol::optional<float> blend, sol::optional<int> prio, OptStr t) {
            s.queueAnimation(n, loop.value_or(false), blend.value_or(0.f), nullptr, prio.value_or(0), tgt(t));
        },
        "clearQueue", [tgt](AnimationSystem& s, OptStr t) { s.clearQueue(tgt(t)); },
        "skipToNextInQueue", [tgt](AnimationSystem& s, OptStr t) { s.skipToNextInQueue(tgt(t)); },
        "setActiveStateMachine", &AnimationSystem::setActiveStateMachine,
        "setStateMachineParam", &AnimationSystem::setStateMachineParam,
        "setStateMachineBool", &AnimationSystem::setStateMachineBool,
        "setStateMachineTrigger", &AnimationSystem::setStateMachineTrigger,
        "getStateMachineState", &AnimationSystem::getStateMachineState,
#ifdef WINENGINE_ENABLE_SPINE
        "loadSpine", &AnimationSystem::loadSpine,
        "playSpineAnimation", &AnimationSystem::playSpineAnimation,
        "setSpineSkin", &AnimationSystem::setSpineSkin,
#endif
        "enableSquashStretch", &AnimationSystem::enableSquashStretch,
        "loadFromJsonFile", &AnimationSystem::loadFromJsonFile,
        "saveToJsonFile", &AnimationSystem::saveToJsonFile
    );
}

float AnimationSystem::getStateMachineParam(const std::string& name) const {
    auto it = m_stateMachines.find(m_activeStateMachine);
    return it != m_stateMachines.end() ? it->second.getParam(name) : 0.f;
}

// =========================================================
// UTILITAIRES
// =========================================================

void AnimationSystem::clear() {
    // Dans update() (ex. un callback) on differe : sinon l'animation en cours serait detruite sous nos pieds
    runOrDefer([this]() {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_animations.clear();
        m_activeAnimations.clear();
        m_layers.clear();
        m_layerOrder.clear();
        m_layerAnimations.clear();
        m_layerTimers.clear();
        m_layerInstances.clear();
        m_ikChains.clear();
        m_ikBonesStorage.clear();
#ifdef WINENGINE_ENABLE_SPINE
        m_spineSkeletons.clear();
#endif
        m_cutters.clear();
        m_transitions.clear();
        m_transitionTimers.clear();
        m_transitionTargets.clear();
        m_transitionProgress.clear();
        m_transitionQueued.clear();
        m_transitionInstances.clear();
        m_animationQueues.clear();
        m_queueProcessing.clear();
        m_squashStretchStates.clear();
        m_stateMachines.clear();
        m_activeStateMachine.clear();
        m_textureCache.clear();
    });
}

void AnimationSystem::reset() {
    clear();
    runOrDefer([this]() {
        m_globalSpeed = 1.f;
        m_globalTime = 0.f;
        m_deltaTime = 0.f;
    });
}

void AnimationSystem::printStats() const {
    WIN_LOG_INFO("=== AnimationSystem Stats ===");
    WIN_LOG_INFO("Total templates: " + std::to_string(m_animations.size()));
    WIN_LOG_INFO("Active entities animated: " + std::to_string(m_activeAnimations.size()));
    WIN_LOG_INFO("Layers: " + std::to_string(m_layers.size()));
    WIN_LOG_INFO("IK Chains: " + std::to_string(m_ikChains.size()));
#ifdef WINENGINE_ENABLE_SPINE
    WIN_LOG_INFO("Spine skeletons: " + std::to_string(m_spineSkeletons.size()));
#endif
    WIN_LOG_INFO("Global speed: " + std::to_string(m_globalSpeed));
    WIN_LOG_INFO("==============================");
}

std::vector<std::string> AnimationSystem::getAnimationNames() const {
    std::vector<std::string> names;
    for (const auto& pair : m_animations) {
        names.push_back(pair.first);
    }
    return names;
}

void AnimationSystem::preloadTextures(const std::vector<std::string>& texturePaths) {
    // Avant : les textures etaient chargees puis immediatement detruites. Elles restent maintenant en cache.
    for (const auto& path : texturePaths) {
        if (loadTextureCached(path)) WIN_LOG_DEBUG("Preloaded texture: " + path);
    }
}

std::shared_ptr<sf::Texture> AnimationSystem::loadTextureCached(const std::string& path) {
    auto it = m_textureCache.find(path);
    if (it != m_textureCache.end()) return it->second;
    auto tex = std::make_shared<sf::Texture>();
    if (!tex->loadFromFile(path)) return nullptr;
    m_textureCache[path] = tex;
    return tex;
}

} // namespace win