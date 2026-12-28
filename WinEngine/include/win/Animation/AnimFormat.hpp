#pragma once

#include <string>
#include <vector>

namespace win {

enum class AnimBoxType {
    Hurt,
    Hit,
    Collision
};

struct AnimBox {
    AnimBoxType type = AnimBoxType::Hurt;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

struct AnimFrame {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    float duration = 0.f;
    float pivotX = 0.f;
    float pivotY = 0.f;
    std::vector<std::string> tags;
    std::vector<AnimBox> boxes;
};

struct AnimClip {
    int version = 1;
    std::string name;
    std::string sheet;
    bool loop = false;
    std::vector<AnimFrame> frames;
};

bool LoadAnimClip(const std::string& path, AnimClip& out, std::string* error = nullptr);
bool SaveAnimClip(const std::string& path, const AnimClip& clip, std::string* error = nullptr);

} // namespace win
