#pragma once

#include "win/Animation/AnimationSystem.hpp"
#include "win/Physics/CollisionSystem.hpp"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace win::tools {

struct FrameShape {
    std::string semantic = "hitbox";
    sf::FloatRect bounds;
    Physics::CollisionShapeData collision;
    std::string name = "Collider";

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& json);
};

struct AnimationFrameData {
    std::string name;
    sf::IntRect rect;
    float duration = 1.f / 12.f;
    sf::Vector2f pivot = {0.5f, 1.f};
    std::vector<FrameShape> shapes;

    nlohmann::json toJson() const;
    void fromJson(const nlohmann::json& json);
};

struct AnimationDocument {
    static constexpr int CurrentVersion = 3;

    std::string spriteSheet;
    std::string clipName = "animation";
    std::vector<std::string> tags;
    SpriteSheetCutterConfig cutterConfig;
    std::vector<AnimationFrameData> frames;

    void setFramesFromCutter(const std::vector<SpriteFrame>& cutFrames, float frameDuration);
    bool validate(std::string* error = nullptr) const;
    bool toRuntimeAnimation(Animation& animation, std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& json, std::string* error = nullptr);
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
};

enum class PaletteMode {
    Indexed,
    Shader
};

struct PaletteAsset {
    static constexpr int CurrentVersion = 1;
    static constexpr std::size_t MaxColors = 256;

    std::string name = "Palette";
    PaletteMode mode = PaletteMode::Indexed;
    std::vector<sf::Color> colors;
    std::vector<sf::Color> sourceColors;

    PaletteAsset();

    bool validate(std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& json, std::string* error = nullptr);
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;

    bool applyToImage(sf::Image& image, std::string* error = nullptr) const;
    bool configureShader(sf::Shader& shader, std::string* error = nullptr) const;
};

struct AnimationProject {
    static constexpr int CurrentVersion = 1;

    std::string name = "Project";
    std::vector<AnimationDocument> clips;
    std::vector<PaletteAsset> palettes;

    bool validate(std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& json, std::string* error = nullptr);
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
};

struct EntityDocument {
    static constexpr int CurrentVersion = 1;

    std::string name = "Entity";
    std::string animationProject;
    std::string defaultClip;

    bool validate(std::string* error = nullptr) const;
    nlohmann::json toJson() const;
    bool fromJson(const nlohmann::json& json, std::string* error = nullptr);
    bool load(const std::filesystem::path& path, std::string* error = nullptr);
    bool save(const std::filesystem::path& path, std::string* error = nullptr) const;
};

} // namespace win::tools
