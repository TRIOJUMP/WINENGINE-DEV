#include "win/Tools/WinToolsAssets.hpp"

#include <cmath>
#include <fstream>

namespace win::tools {
namespace {

bool fail(std::string* error, const std::string& message) {
    if (error) {
        *error = message;
    }
    return false;
}

bool isFinite(float value) {
    return std::isfinite(value);
}

nlohmann::json colorToJson(const sf::Color& color) {
    return nlohmann::json::array({color.r, color.g, color.b, color.a});
}

sf::Color colorFromJson(const nlohmann::json& json) {
    if (!json.is_array() || json.size() != 4) {
        throw std::invalid_argument("color must be an RGBA array");
    }
    for (const auto& component : json) {
        if (!component.is_number_integer()) {
            throw std::invalid_argument("RGBA components must be integers");
        }
        const int value = component.get<int>();
        if (value < 0 || value > 255) {
            throw std::invalid_argument("RGBA components must be between 0 and 255");
        }
    }
    return {
        static_cast<std::uint8_t>(json[0].get<int>()),
        static_cast<std::uint8_t>(json[1].get<int>()),
        static_cast<std::uint8_t>(json[2].get<int>()),
        static_cast<std::uint8_t>(json[3].get<int>())
    };
}

nlohmann::json vectorToJson(const sf::Vector2f& vector) {
    return nlohmann::json::array({vector.x, vector.y});
}

sf::Vector2f vectorFromJson(const nlohmann::json& json) {
    if (!json.is_array() || json.size() != 2 ||
        !json[0].is_number() || !json[1].is_number()) {
        throw std::invalid_argument("collision vector must contain two numbers");
    }
    return {json[0].get<float>(), json[1].get<float>()};
}

nlohmann::json collisionToJson(const Physics::CollisionShapeData& collision) {
    nlohmann::json vertices = nlohmann::json::array();
    for (const auto& vertex : collision.vertices) {
        vertices.push_back(vectorToJson(vertex));
    }
    nlohmann::json normals = nlohmann::json::array();
    for (const auto& normal : collision.normals) {
        normals.push_back(vectorToJson(normal));
    }
    return {
        {"type", static_cast<int>(collision.type)},
        {"size", vectorToJson(collision.size)},
        {"radius", collision.radius},
        {"capsule_radius", collision.capsuleRadius},
        {"capsule_height", collision.capsuleHeight},
        {"vertices", std::move(vertices)},
        {"normals", std::move(normals)},
        {"edges", collision.edges},
        {"start", vectorToJson(collision.start)},
        {"end", vectorToJson(collision.end)},
        {"point", vectorToJson(collision.point)},
        {"offset", vectorToJson(collision.offset)},
        {"rotation", collision.rotation}
    };
}

void collisionFromJson(
    const nlohmann::json& json, Physics::CollisionShapeData& collision) {
    const int type = json.at("type").get<int>();
    if (type < static_cast<int>(Physics::CollisionShape::Box) ||
        type > static_cast<int>(Physics::CollisionShape::Point)) {
        throw std::invalid_argument("collision shape type is invalid");
    }
    collision.type = static_cast<Physics::CollisionShape>(type);
    collision.size = vectorFromJson(json.at("size"));
    collision.radius = json.at("radius").get<float>();
    collision.capsuleRadius = json.at("capsule_radius").get<float>();
    collision.capsuleHeight = json.at("capsule_height").get<float>();
    collision.vertices.clear();
    for (const auto& vertex : json.at("vertices")) {
        collision.vertices.push_back(vectorFromJson(vertex));
    }
    collision.normals.clear();
    for (const auto& normal : json.at("normals")) {
        collision.normals.push_back(vectorFromJson(normal));
    }
    collision.edges = json.at("edges").get<std::vector<float>>();
    collision.start = vectorFromJson(json.at("start"));
    collision.end = vectorFromJson(json.at("end"));
    collision.point = vectorFromJson(json.at("point"));
    collision.offset = vectorFromJson(json.at("offset"));
    collision.rotation = json.at("rotation").get<float>();
}

} // namespace

nlohmann::json FrameShape::toJson() const {
    auto collisionData = collision;
    if (collisionData.size.x <= 0.f || collisionData.size.y <= 0.f) {
        collisionData.size = bounds.size;
        collisionData.offset = bounds.position;
    }
    return {
        {"name", name},
        {"semantic", semantic},
        {"rect", {{"x", bounds.position.x}, {"y", bounds.position.y},
                  {"w", bounds.size.x}, {"h", bounds.size.y}}},
        {"collision", collisionToJson(collisionData)}
    };
}

void FrameShape::fromJson(const nlohmann::json& json) {
    name = json.value("name", std::string{});
    semantic = json.at("semantic").get<std::string>();
    const auto& rect = json.at("rect");
    bounds = sf::FloatRect(
        {rect.at("x").get<float>(), rect.at("y").get<float>()},
        {rect.at("w").get<float>(), rect.at("h").get<float>()});
    collision = {};
    collision.size = bounds.size;
    collision.offset = bounds.position;
    if (json.contains("collision")) {
        collisionFromJson(json.at("collision"), collision);
    }
}

nlohmann::json AnimationFrameData::toJson() const {
    nlohmann::json shapeList = nlohmann::json::array();
    for (const auto& shape : shapes) {
        shapeList.push_back(shape.toJson());
    }
    return {
        {"name", name},
        {"rect", {{"x", rect.position.x}, {"y", rect.position.y},
                  {"w", rect.size.x}, {"h", rect.size.y}}},
        {"duration", duration},
        {"pivot", {pivot.x, pivot.y}},
        {"shapes", std::move(shapeList)}
    };
}

void AnimationFrameData::fromJson(const nlohmann::json& json) {
    name = json.value("name", std::string{});
    const auto& frameRect = json.at("rect");
    rect = sf::IntRect(
        {frameRect.at("x").get<int>(), frameRect.at("y").get<int>()},
        {frameRect.at("w").get<int>(), frameRect.at("h").get<int>()});
    duration = json.at("duration").get<float>();
    const auto& pivotJson = json.at("pivot");
    if (!pivotJson.is_array() || pivotJson.size() != 2) {
        throw std::invalid_argument("frame pivot must contain two numbers");
    }
    pivot = {pivotJson[0].get<float>(), pivotJson[1].get<float>()};
    shapes.clear();
    std::size_t shapeIndex = 0;
    for (const auto& shapeJson : json.value("shapes", nlohmann::json::array())) {
        FrameShape shape;
        shape.fromJson(shapeJson);
        if (shape.name.empty()) {
            shape.name = "Collider " + std::to_string(shapeIndex + 1);
        }
        shapes.push_back(std::move(shape));
        ++shapeIndex;
    }
}

void AnimationDocument::setFramesFromCutter(
    const std::vector<SpriteFrame>& cutFrames, float frameDuration) {
    frames.clear();
    frames.reserve(cutFrames.size());
    for (const auto& cutFrame : cutFrames) {
        AnimationFrameData frame;
        frame.name = cutFrame.name;
        frame.rect = cutFrame.rect;
        frame.duration = frameDuration;
        frame.pivot = cutFrame.pivot;
        frames.push_back(std::move(frame));
    }
}

bool AnimationDocument::validate(std::string* error) const {
    if (clipName.empty()) {
        return fail(error, "animation clip name cannot be empty");
    }
    for (std::size_t index = 0; index < tags.size(); ++index) {
        if (tags[index].empty()) {
            return fail(error, "animation tag " + std::to_string(index) + " is empty");
        }
    }
    const int cutterMode = static_cast<int>(cutterConfig.mode);
    if (cutterMode < 0 || cutterMode > 4) {
        return fail(error, "sprite-sheet cutter mode is invalid");
    }
    for (std::size_t index = 0; index < frames.size(); ++index) {
        const auto& frame = frames[index];
        if (frame.rect.position.x < 0 || frame.rect.position.y < 0 ||
            frame.rect.size.x <= 0 || frame.rect.size.y <= 0) {
            return fail(error, "frame " + std::to_string(index) +
                               " must have a non-negative origin and positive size");
        }
        if (!isFinite(frame.duration) || frame.duration <= 0.f ||
            !isFinite(frame.pivot.x) || !isFinite(frame.pivot.y)) {
            return fail(error, "frame " + std::to_string(index) +
                               " has an invalid duration or pivot");
        }
        for (std::size_t shapeIndex = 0; shapeIndex < frame.shapes.size(); ++shapeIndex) {
            const auto& shape = frame.shapes[shapeIndex];
            if (shape.semantic.empty() || !isFinite(shape.bounds.position.x) ||
                !isFinite(shape.bounds.position.y) || !isFinite(shape.bounds.size.x) ||
                !isFinite(shape.bounds.size.y) || shape.bounds.size.x <= 0.f ||
                shape.bounds.size.y <= 0.f) {
                return fail(error, "frame " + std::to_string(index) + ", shape " +
                                   std::to_string(shapeIndex) + " is invalid");
            }
            const int collisionType = static_cast<int>(shape.collision.type);
            if (collisionType < static_cast<int>(Physics::CollisionShape::Box) ||
                collisionType > static_cast<int>(Physics::CollisionShape::Point) ||
                !isFinite(shape.collision.offset.x) ||
                !isFinite(shape.collision.offset.y) ||
                !isFinite(shape.collision.rotation) ||
                !isFinite(shape.collision.radius) ||
                !isFinite(shape.collision.size.x) ||
                !isFinite(shape.collision.size.y) ||
                !isFinite(shape.collision.capsuleRadius) ||
                !isFinite(shape.collision.capsuleHeight)) {
                return fail(error, "frame " + std::to_string(index) + ", shape " +
                                   std::to_string(shapeIndex) +
                                   " has invalid physics shape data");
            }
            for (const auto& vertex : shape.collision.vertices) {
                if (!isFinite(vertex.x) || !isFinite(vertex.y)) {
                    return fail(error, "frame " + std::to_string(index) + ", shape " +
                                       std::to_string(shapeIndex) +
                                       " has an invalid polygon vertex");
                }
            }
        }
    }
    return true;
}

bool AnimationDocument::toRuntimeAnimation(Animation& animation, std::string* error) const {
    if (!validate(error)) {
        return false;
    }
    if (frames.empty()) {
        return fail(error, "animation document has no frames");
    }
    if (spriteSheet.empty()) {
        return fail(error, "animation document has no spritesheet path");
    }

    Animation runtime;
    runtime.name = clipName;
    runtime.tags = tags;
    runtime.type = AnimationType::Spritesheet;
    runtime.texturePath = spriteSheet;
    runtime.cutterConfig = cutterConfig;
    runtime.frameCount = static_cast<int>(frames.size());
    runtime.duration = 0.f;
    runtime.frameRects.reserve(frames.size());
    runtime.customFrameTimes.reserve(frames.size());
    runtime.cutFrames.reserve(frames.size());
    runtime.frameColliders.reserve(frames.size());
    for (std::size_t index = 0; index < frames.size(); ++index) {
        const auto& source = frames[index];
        runtime.frameRects.push_back(source.rect);
        runtime.customFrameTimes.push_back(source.duration);
        runtime.duration += source.duration;

        SpriteFrame cutFrame;
        cutFrame.name = source.name;
        cutFrame.index = static_cast<int>(index);
        cutFrame.rect = source.rect;
        cutFrame.pivot = source.pivot;
        cutFrame.duration = source.duration;
        runtime.cutFrames.push_back(std::move(cutFrame));

        std::vector<AnimationFrameCollider> colliders;
        colliders.reserve(source.shapes.size());
        for (const auto& sourceShape : source.shapes) {
            AnimationFrameCollider collider;
            collider.name = sourceShape.name;
            collider.semantic = sourceShape.semantic;
            collider.shape = sourceShape.collision;
            if (collider.shape.size.x <= 0.f || collider.shape.size.y <= 0.f) {
                collider.shape.offset = sourceShape.bounds.position;
                collider.shape.size = sourceShape.bounds.size;
            }
            if (collider.shape.type == Physics::CollisionShape::Circle &&
                collider.shape.radius <= 0.f) {
                collider.shape.radius =
                    std::min(sourceShape.bounds.size.x, sourceShape.bounds.size.y) * 0.5f;
            }
            if (collider.shape.type == Physics::CollisionShape::Capsule) {
                if (collider.shape.capsuleRadius <= 0.f) {
                    collider.shape.capsuleRadius =
                        std::min(sourceShape.bounds.size.x, sourceShape.bounds.size.y) * 0.5f;
                }
                if (collider.shape.capsuleHeight <= 0.f) {
                    collider.shape.capsuleHeight = sourceShape.bounds.size.y;
                }
            }
            if (collider.shape.type == Physics::CollisionShape::Polygon &&
                collider.shape.vertices.empty()) {
                collider.shape.vertices = {
                    {0.f, 0.f},
                    {sourceShape.bounds.size.x, 0.f},
                    {sourceShape.bounds.size.x, sourceShape.bounds.size.y},
                    {0.f, sourceShape.bounds.size.y}
                };
            }
            colliders.push_back(std::move(collider));
        }
        runtime.frameColliders.push_back(std::move(colliders));
    }
    runtime.frameWidth = frames.front().rect.size.x;
    runtime.frameHeight = frames.front().rect.size.y;
    runtime.frameTime = frames.front().duration;
    runtime.useAutoCut = false;
    animation = std::move(runtime);
    return true;
}

nlohmann::json AnimationDocument::toJson() const {
    nlohmann::json frameList = nlohmann::json::array();
    for (const auto& frame : frames) {
        frameList.push_back(frame.toJson());
    }
    return {
        {"format", "wintools.animation"},
        {"version", CurrentVersion},
        {"spriteSheet", spriteSheet},
        {"clipName", clipName},
        {"tags", tags},
        {"cutter", cutterConfig.toJson()},
        {"frames", std::move(frameList)}
    };
}

bool AnimationDocument::fromJson(const nlohmann::json& json, std::string* error) {
    try {
        if (json.at("format") != "wintools.animation") {
            return fail(error, "unsupported animation document format");
        }
        const int version = json.at("version").get<int>();
        if (version < 1 || version > CurrentVersion) {
            return fail(error, "unsupported animation document version");
        }
        AnimationDocument parsed;
        parsed.spriteSheet = json.value("spriteSheet", std::string{});
        parsed.clipName = json.at("clipName").get<std::string>();
        if (json.contains("tags")) {
            parsed.tags = json.at("tags").get<std::vector<std::string>>();
        }
        parsed.cutterConfig.fromJson(json.at("cutter"));
        for (const auto& frameJson : json.at("frames")) {
            AnimationFrameData frame;
            frame.fromJson(frameJson);
            parsed.frames.push_back(std::move(frame));
        }
        if (!parsed.validate(error)) {
            return false;
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& exception) {
        return fail(error, std::string("invalid animation document: ") + exception.what());
    }
}

bool AnimationDocument::load(const std::filesystem::path& path, std::string* error) {
    std::ifstream input(path);
    if (!input) {
        return fail(error, "cannot open animation document: " + path.string());
    }
    try {
        nlohmann::json json;
        input >> json;
        return fromJson(json, error);
    } catch (const std::exception& exception) {
        return fail(error, std::string("cannot read animation document: ") + exception.what());
    }
}

bool AnimationDocument::save(const std::filesystem::path& path, std::string* error) const {
    if (!validate(error)) {
        return false;
    }
    std::ofstream output(path);
    if (!output) {
        return fail(error, "cannot create animation document: " + path.string());
    }
    output << toJson().dump(2) << '\n';
    if (!output) {
        return fail(error, "failed while writing animation document: " + path.string());
    }
    return true;
}

PaletteAsset::PaletteAsset() {
    colors.reserve(MaxColors);
    for (std::size_t index = 0; index < MaxColors; ++index) {
        const auto value = static_cast<std::uint8_t>(index);
        colors.emplace_back(value, value, value, 255);
    }
}

bool PaletteAsset::validate(std::string* error) const {
    if (name.empty()) {
        return fail(error, "palette name cannot be empty");
    }
    if (colors.empty() || colors.size() > MaxColors) {
        return fail(error, "palette must contain between 1 and 256 colors");
    }
    if (!sourceColors.empty() && sourceColors.size() != colors.size()) {
        return fail(error, "source and replacement palettes must have the same number of colors");
    }
    return true;
}

nlohmann::json PaletteAsset::toJson() const {
    nlohmann::json colorList = nlohmann::json::array();
    for (const auto& color : colors) {
        colorList.push_back(colorToJson(color));
    }
    nlohmann::json result = {
        {"format", "wintools.palette"},
        {"version", CurrentVersion},
        {"name", name},
        {"mode", mode == PaletteMode::Indexed ? "indexed" : "shader"},
        {"colors", std::move(colorList)}
    };
    if (!sourceColors.empty()) {
        nlohmann::json sourceColorList = nlohmann::json::array();
        for (const auto& color : sourceColors) {
            sourceColorList.push_back(colorToJson(color));
        }
        result["sourceColors"] = std::move(sourceColorList);
    }
    return result;
}

bool PaletteAsset::fromJson(const nlohmann::json& json, std::string* error) {
    try {
        if (json.at("format") != "wintools.palette") {
            return fail(error, "unsupported palette format");
        }
        if (json.at("version").get<int>() != CurrentVersion) {
            return fail(error, "unsupported palette version");
        }
        PaletteAsset parsed;
        parsed.name = json.at("name").get<std::string>();
        const auto modeName = json.at("mode").get<std::string>();
        if (modeName == "indexed") {
            parsed.mode = PaletteMode::Indexed;
        } else if (modeName == "shader") {
            parsed.mode = PaletteMode::Shader;
        } else {
            return fail(error, "unsupported palette mode: " + modeName);
        }
        parsed.colors.clear();
        for (const auto& colorJson : json.at("colors")) {
            parsed.colors.push_back(colorFromJson(colorJson));
        }
        if (json.contains("sourceColors")) {
            for (const auto& colorJson : json.at("sourceColors")) {
                parsed.sourceColors.push_back(colorFromJson(colorJson));
            }
        }
        if (!parsed.validate(error)) {
            return false;
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& exception) {
        return fail(error, std::string("invalid palette asset: ") + exception.what());
    }
}

bool PaletteAsset::load(const std::filesystem::path& path, std::string* error) {
    std::ifstream input(path);
    if (!input) {
        return fail(error, "cannot open palette asset: " + path.string());
    }
    try {
        nlohmann::json json;
        input >> json;
        return fromJson(json, error);
    } catch (const std::exception& exception) {
        return fail(error, std::string("cannot read palette asset: ") + exception.what());
    }
}

bool PaletteAsset::save(const std::filesystem::path& path, std::string* error) const {
    if (!validate(error)) {
        return false;
    }
    std::ofstream output(path);
    if (!output) {
        return fail(error, "cannot create palette asset: " + path.string());
    }
    output << toJson().dump(2) << '\n';
    if (!output) {
        return fail(error, "failed while writing palette asset: " + path.string());
    }
    return true;
}

bool PaletteAsset::applyToImage(sf::Image& image, std::string* error) const {
    if (!validate(error)) {
        return false;
    }
    const sf::Vector2u imageSize = image.getSize();
    for (unsigned int y = 0; y < imageSize.y; ++y) {
        for (unsigned int x = 0; x < imageSize.x; ++x) {
            sf::Color pixel = image.getPixel({x, y});
            if (!sourceColors.empty()) {
                if (pixel.a == 0) {
                    continue;
                }
                const auto source = std::find(sourceColors.begin(), sourceColors.end(), pixel);
                if (source == sourceColors.end()) {
                    continue;
                }
                const std::size_t index = static_cast<std::size_t>(
                    std::distance(sourceColors.begin(), source));
                sf::Color replacement = colors[index];
                replacement.a = static_cast<std::uint8_t>(
                    (static_cast<unsigned int>(replacement.a) * pixel.a + 127u) / 255u);
                image.setPixel({x, y}, replacement);
                continue;
            }
            if (pixel.a == 0 || pixel.r >= colors.size()) {
                continue;
            }
            sf::Color color = colors[pixel.r];
            color.a = static_cast<std::uint8_t>(
                (static_cast<unsigned int>(color.a) * pixel.a + 127u) / 255u);
            image.setPixel({x, y}, color);
        }
    }
    return true;
}

bool PaletteAsset::configureShader(sf::Shader& shader, std::string* error) const {
    if (!validate(error)) {
        return false;
    }
    if (!sf::Shader::isAvailable()) {
        return fail(error, "SFML GLSL shaders are unavailable on this system");
    }
    static constexpr const char* FragmentShader = R"glsl(
uniform sampler2D texture;
uniform int paletteSize;
uniform int useSourceColors;
uniform vec4 paletteColors[256];
uniform vec4 paletteSourceColors[256];

void main()
{
    vec4 source = texture2D(texture, gl_TexCoord[0].xy);
    if (source.a == 0.0)
    {
        gl_FragColor = source;
        return;
    }
    if (useSourceColors != 0)
    {
        for (int i = 0; i < paletteSize; ++i)
        {
            if (distance(source, paletteSourceColors[i]) < 0.0001)
            {
                vec4 target = paletteColors[i];
                target.a *= source.a;
                gl_FragColor = target;
                return;
            }
        }
        gl_FragColor = source;
        return;
    }
    int index = int(floor(source.r * 255.0 + 0.5));
    if (source.a == 0.0 || index >= paletteSize)
    {
        gl_FragColor = source;
        return;
    }
    vec4 target = paletteColors[index];
    target.a *= source.a;
    gl_FragColor = target;
}
)glsl";
    if (!shader.loadFromMemory(FragmentShader, sf::Shader::Type::Fragment)) {
        return fail(error, "SFML could not compile the palette GLSL shader");
    }
    std::array<sf::Glsl::Vec4, MaxColors> shaderColors{};
    std::array<sf::Glsl::Vec4, MaxColors> shaderSourceColors{};
    for (std::size_t index = 0; index < MaxColors; ++index) {
        const sf::Color color = index < colors.size() ? colors[index] : sf::Color::Transparent;
        const sf::Color source = index < sourceColors.size()
            ? sourceColors[index]
            : sf::Color::Transparent;
        shaderColors[index] = sf::Glsl::Vec4(
            static_cast<float>(color.r) / 255.f,
            static_cast<float>(color.g) / 255.f,
            static_cast<float>(color.b) / 255.f,
            static_cast<float>(color.a) / 255.f);
        shaderSourceColors[index] = sf::Glsl::Vec4(
            static_cast<float>(source.r) / 255.f,
            static_cast<float>(source.g) / 255.f,
            static_cast<float>(source.b) / 255.f,
            static_cast<float>(source.a) / 255.f);
    }
    shader.setUniform("texture", sf::Shader::CurrentTexture);
    shader.setUniform("paletteSize", static_cast<int>(colors.size()));
    shader.setUniform("useSourceColors", sourceColors.empty() ? 0 : 1);
    shader.setUniformArray("paletteColors", shaderColors.data(), shaderColors.size());
    shader.setUniformArray("paletteSourceColors", shaderSourceColors.data(), shaderSourceColors.size());
    return true;
}

bool AnimationProject::validate(std::string* error) const {
    if (name.empty()) {
        return fail(error, "animation project name cannot be empty");
    }
    std::unordered_set<std::string> clipNames;
    for (std::size_t index = 0; index < clips.size(); ++index) {
        if (!clips[index].validate(error)) {
            return fail(error, "clip " + std::to_string(index) + ": " +
                (error ? *error : std::string("invalid animation")));
        }
        if (!clipNames.insert(clips[index].clipName).second) {
            return fail(error, "animation project contains duplicate clip name: " +
                               clips[index].clipName);
        }
    }
    std::unordered_set<std::string> paletteNames;
    for (std::size_t index = 0; index < palettes.size(); ++index) {
        if (!palettes[index].validate(error)) {
            return fail(error, "palette " + std::to_string(index) + ": " +
                (error ? *error : std::string("invalid palette")));
        }
        if (!paletteNames.insert(palettes[index].name).second) {
            return fail(error, "animation project contains duplicate palette name: " +
                               palettes[index].name);
        }
    }
    return true;
}

nlohmann::json AnimationProject::toJson() const {
    nlohmann::json clipList = nlohmann::json::array();
    for (const auto& clip : clips) {
        clipList.push_back(clip.toJson());
    }
    nlohmann::json paletteList = nlohmann::json::array();
    for (const auto& palette : palettes) {
        paletteList.push_back(palette.toJson());
    }
    return {
        {"format", "wintools.project"},
        {"version", CurrentVersion},
        {"name", name},
        {"clips", std::move(clipList)},
        {"palettes", std::move(paletteList)}
    };
}

bool AnimationProject::fromJson(const nlohmann::json& json, std::string* error) {
    try {
        if (json.at("format") != "wintools.project") {
            return fail(error, "unsupported animation project format");
        }
        if (json.at("version").get<int>() != CurrentVersion) {
            return fail(error, "unsupported animation project version");
        }
        AnimationProject parsed;
        parsed.name = json.at("name").get<std::string>();
        for (const auto& clipJson : json.at("clips")) {
            AnimationDocument clip;
            if (!clip.fromJson(clipJson, error)) {
                return false;
            }
            parsed.clips.push_back(std::move(clip));
        }
        for (const auto& paletteJson :
             json.value("palettes", nlohmann::json::array())) {
            PaletteAsset palette;
            if (!palette.fromJson(paletteJson, error)) {
                return false;
            }
            parsed.palettes.push_back(std::move(palette));
        }
        if (!parsed.validate(error)) {
            return false;
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& exception) {
        return fail(error, std::string("invalid animation project: ") + exception.what());
    }
}

bool AnimationProject::load(const std::filesystem::path& path, std::string* error) {
    std::ifstream input(path);
    if (!input) {
        return fail(error, "cannot open animation project: " + path.string());
    }
    try {
        nlohmann::json json;
        input >> json;
        return fromJson(json, error);
    } catch (const std::exception& exception) {
        return fail(error, std::string("cannot read animation project: ") + exception.what());
    }
}

bool AnimationProject::save(const std::filesystem::path& path, std::string* error) const {
    if (!validate(error)) {
        return false;
    }
    std::ofstream output(path);
    if (!output) {
        return fail(error, "cannot create animation project: " + path.string());
    }
    output << toJson().dump(2) << '\n';
    if (!output) {
        return fail(error, "failed while writing animation project: " + path.string());
    }
    return true;
}

bool EntityDocument::validate(std::string* error) const {
    if (name.empty()) {
        return fail(error, "entity name cannot be empty");
    }
    if (animationProject.empty() && !defaultClip.empty()) {
        return fail(error, "entity default clip requires an animation project");
    }
    return true;
}

nlohmann::json EntityDocument::toJson() const {
    return {
        {"format", "wintools.entity"},
        {"version", CurrentVersion},
        {"name", name},
        {"animation_project", animationProject},
        {"default_clip", defaultClip}
    };
}

bool EntityDocument::fromJson(const nlohmann::json& json, std::string* error) {
    try {
        if (json.at("format") != "wintools.entity") {
            return fail(error, "unsupported entity document format");
        }
        if (json.at("version").get<int>() != CurrentVersion) {
            return fail(error, "unsupported entity document version");
        }
        EntityDocument parsed;
        parsed.name = json.at("name").get<std::string>();
        parsed.animationProject = json.value("animation_project", std::string{});
        parsed.defaultClip = json.value("default_clip", std::string{});
        if (!parsed.validate(error)) {
            return false;
        }
        *this = std::move(parsed);
        return true;
    } catch (const std::exception& exception) {
        return fail(error, std::string("invalid entity document: ") + exception.what());
    }
}

bool EntityDocument::load(const std::filesystem::path& path, std::string* error) {
    std::ifstream input(path);
    if (!input) {
        return fail(error, "cannot open entity document: " + path.string());
    }
    try {
        nlohmann::json json;
        input >> json;
        return fromJson(json, error);
    } catch (const std::exception& exception) {
        return fail(error, std::string("cannot read entity document: ") + exception.what());
    }
}

bool EntityDocument::save(const std::filesystem::path& path, std::string* error) const {
    if (!validate(error)) {
        return false;
    }
    std::ofstream output(path);
    if (!output) {
        return fail(error, "cannot create entity document: " + path.string());
    }
    output << toJson().dump(2) << '\n';
    if (!output) {
        return fail(error, "failed while writing entity document: " + path.string());
    }
    return true;
}

} // namespace win::tools
