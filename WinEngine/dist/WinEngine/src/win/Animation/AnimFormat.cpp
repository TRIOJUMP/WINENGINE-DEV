#include "win/Animation/AnimFormat.hpp"

#include <cmath>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <utility>

#include <nlohmann/json.hpp>

namespace win {
namespace {

using Json = nlohmann::json;

void setError(std::string* error, const std::string& message) {
    if (error) {
        *error = message;
    }
}

bool hasExactKeys(const Json& value, std::initializer_list<const char*> keys) {
    if (!value.is_object() || value.size() != keys.size()) {
        return false;
    }
    for (const char* key : keys) {
        if (!value.contains(key)) {
            return false;
        }
    }
    return true;
}

bool readInt(const Json& value, const char* key, int& out, const std::string& context,
             std::string* error) {
    const Json& field = value.at(key);
    if (!field.is_number_integer()) {
        setError(error, context + "." + key + " must be an integer");
        return false;
    }

    if (field.is_number_unsigned()) {
        const auto number = field.get<Json::number_unsigned_t>();
        if (number > static_cast<Json::number_unsigned_t>(std::numeric_limits<int>::max())) {
            setError(error, context + "." + key + " is outside the supported integer range");
            return false;
        }
        out = static_cast<int>(number);
    } else {
        const auto number = field.get<Json::number_integer_t>();
        if (number < std::numeric_limits<int>::min() ||
            number > std::numeric_limits<int>::max()) {
            setError(error, context + "." + key + " is outside the supported integer range");
            return false;
        }
        out = static_cast<int>(number);
    }
    return true;
}

bool readFloat(const Json& value, const char* key, float& out, const std::string& context,
               std::string* error) {
    const Json& field = value.at(key);
    if (!field.is_number()) {
        setError(error, context + "." + key + " must be a number");
        return false;
    }

    const float number = static_cast<float>(field.get<double>());
    if (!std::isfinite(number)) {
        setError(error, context + "." + key + " must be finite and representable as a float");
        return false;
    }
    out = number;
    return true;
}

const char* boxTypeName(AnimBoxType type) {
    switch (type) {
    case AnimBoxType::Hurt: return "hurt";
    case AnimBoxType::Hit: return "hit";
    case AnimBoxType::Collision: return "collision";
    }
    return nullptr;
}

bool readBoxType(const Json& value, AnimBoxType& out, const std::string& context,
                 std::string* error) {
    if (!value.is_string()) {
        setError(error, context + ".type must be hurt, hit, or collision");
        return false;
    }
    const std::string type = value.get<std::string>();
    if (type == "hurt") {
        out = AnimBoxType::Hurt;
    } else if (type == "hit") {
        out = AnimBoxType::Hit;
    } else if (type == "collision") {
        out = AnimBoxType::Collision;
    } else {
        setError(error, context + ".type must be hurt, hit, or collision");
        return false;
    }
    return true;
}

bool validateClip(const AnimClip& clip, std::string* error) {
    if (clip.version != 1) {
        setError(error, "clip.version must be 1");
        return false;
    }
    for (std::size_t i = 0; i < clip.frames.size(); ++i) {
        const AnimFrame& frame = clip.frames[i];
        if (!std::isfinite(frame.duration) || !std::isfinite(frame.pivotX) ||
            !std::isfinite(frame.pivotY)) {
            setError(error, "clip.frames[" + std::to_string(i) +
                                "] contains a non-finite number");
            return false;
        }
        for (std::size_t j = 0; j < frame.boxes.size(); ++j) {
            const AnimBox& box = frame.boxes[j];
            const std::string context = "clip.frames[" + std::to_string(i) +
                                        "].boxes[" + std::to_string(j) + "]";
            if (!boxTypeName(box.type)) {
                setError(error, context + ".type is invalid");
                return false;
            }
            if (box.w <= 0 || box.h <= 0) {
                setError(error, context + " width and height must be positive");
                return false;
            }
        }
    }
    return true;
}

bool parseClip(const Json& json, AnimClip& clip, std::string* error) {
    if (!hasExactKeys(json, {"version", "name", "sheet", "loop", "frames"})) {
        setError(error, "clip must contain exactly version, name, sheet, loop, and frames");
        return false;
    }

    if (!readInt(json, "version", clip.version, "clip", error)) {
        return false;
    }
    if (clip.version != 1) {
        setError(error, "clip.version must be 1");
        return false;
    }
    if (!json.at("name").is_string()) {
        setError(error, "clip.name must be a string");
        return false;
    }
    if (!json.at("sheet").is_string()) {
        setError(error, "clip.sheet must be a string");
        return false;
    }
    if (!json.at("loop").is_boolean()) {
        setError(error, "clip.loop must be a boolean");
        return false;
    }
    if (!json.at("frames").is_array()) {
        setError(error, "clip.frames must be an array");
        return false;
    }

    clip.name = json.at("name").get<std::string>();
    clip.sheet = json.at("sheet").get<std::string>();
    clip.loop = json.at("loop").get<bool>();
    clip.frames.clear();
    clip.frames.reserve(json.at("frames").size());

    for (std::size_t i = 0; i < json.at("frames").size(); ++i) {
        const Json& frameJson = json.at("frames")[i];
        const std::string context = "clip.frames[" + std::to_string(i) + "]";
        const bool hasBoxes = frameJson.is_object() && frameJson.contains("boxes");
        if (!hasExactKeys(frameJson, hasBoxes
                ? std::initializer_list<const char*>{
                      "x", "y", "w", "h", "duration", "pivotX", "pivotY", "tags", "boxes"}
                : std::initializer_list<const char*>{
                      "x", "y", "w", "h", "duration", "pivotX", "pivotY", "tags"})) {
            setError(error, context +
                                " must contain frame fields and optional boxes");
            return false;
        }

        AnimFrame frame;
        if (!readInt(frameJson, "x", frame.x, context, error) ||
            !readInt(frameJson, "y", frame.y, context, error) ||
            !readInt(frameJson, "w", frame.w, context, error) ||
            !readInt(frameJson, "h", frame.h, context, error) ||
            !readFloat(frameJson, "duration", frame.duration, context, error) ||
            !readFloat(frameJson, "pivotX", frame.pivotX, context, error) ||
            !readFloat(frameJson, "pivotY", frame.pivotY, context, error)) {
            return false;
        }
        if (!frameJson.at("tags").is_array()) {
            setError(error, context + ".tags must be an array of strings");
            return false;
        }
        for (const Json& tag : frameJson.at("tags")) {
            if (!tag.is_string()) {
                setError(error, context + ".tags must be an array of strings");
                return false;
            }
            frame.tags.push_back(tag.get<std::string>());
        }
        if (hasBoxes) {
            if (!frameJson.at("boxes").is_array()) {
                setError(error, context + ".boxes must be an array");
                return false;
            }
            for (std::size_t j = 0; j < frameJson.at("boxes").size(); ++j) {
                const Json& boxJson = frameJson.at("boxes")[j];
                const std::string boxContext =
                    context + ".boxes[" + std::to_string(j) + "]";
                if (!hasExactKeys(boxJson, {"type", "x", "y", "w", "h"})) {
                    setError(error, boxContext + " must contain exactly type, x, y, w, and h");
                    return false;
                }
                AnimBox box;
                if (!readBoxType(boxJson.at("type"), box.type, boxContext, error) ||
                    !readInt(boxJson, "x", box.x, boxContext, error) ||
                    !readInt(boxJson, "y", box.y, boxContext, error) ||
                    !readInt(boxJson, "w", box.w, boxContext, error) ||
                    !readInt(boxJson, "h", box.h, boxContext, error)) {
                    return false;
                }
                if (box.w <= 0 || box.h <= 0) {
                    setError(error, boxContext + " width and height must be positive");
                    return false;
                }
                frame.boxes.push_back(box);
            }
        }
        clip.frames.push_back(std::move(frame));
    }
    return true;
}

Json toJson(const AnimClip& clip) {
    Json frames = Json::array();
    for (const AnimFrame& frame : clip.frames) {
        Json boxes = Json::array();
        for (const AnimBox& box : frame.boxes) {
            boxes.push_back({
                {"type", boxTypeName(box.type)},
                {"x", box.x},
                {"y", box.y},
                {"w", box.w},
                {"h", box.h}
            });
        }
        frames.push_back({
            {"x", frame.x},
            {"y", frame.y},
            {"w", frame.w},
            {"h", frame.h},
            {"duration", frame.duration},
            {"pivotX", frame.pivotX},
            {"pivotY", frame.pivotY},
            {"tags", frame.tags},
            {"boxes", std::move(boxes)}
        });
    }
    return {
        {"version", clip.version},
        {"name", clip.name},
        {"sheet", clip.sheet},
        {"loop", clip.loop},
        {"frames", std::move(frames)}
    };
}

} // namespace

bool LoadAnimClip(const std::string& path, AnimClip& out, std::string* error) {
    if (error) {
        error->clear();
    }
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        setError(error, "Unable to open animation clip for reading: " + path);
        return false;
    }

    try {
        const Json json = Json::parse(input);
        if (input.bad()) {
            setError(error, "Unable to read animation clip: " + path);
            return false;
        }
        AnimClip parsed;
        if (!parseClip(json, parsed, error)) {
            return false;
        }
        out = std::move(parsed);
        return true;
    } catch (const Json::parse_error& exception) {
        setError(error, "Invalid animation clip JSON: " + std::string(exception.what()));
        return false;
    }
}

bool SaveAnimClip(const std::string& path, const AnimClip& clip, std::string* error) {
    if (error) {
        error->clear();
    }
    if (!validateClip(clip, error)) {
        return false;
    }

    std::string serialized;
    try {
        serialized = toJson(clip).dump(2);
    } catch (const Json::exception& exception) {
        setError(error, "Unable to serialize animation clip: " + std::string(exception.what()));
        return false;
    }

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        setError(error, "Unable to open animation clip for writing: " + path);
        return false;
    }
    output << serialized << '\n';
    output.flush();
    if (!output) {
        setError(error, "Unable to write animation clip: " + path);
        return false;
    }
    return true;
}

} // namespace win
