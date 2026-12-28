#pragma once

#include <SFML/Graphics/Image.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace wintools {

bool exportFramesAsPng(
    const sf::Image& spritesheet,
    const std::vector<sf::IntRect>& frames,
    const std::filesystem::path& selectedPngPath,
    std::vector<std::filesystem::path>* writtenFiles = nullptr,
    std::string* error = nullptr);

} // namespace wintools
