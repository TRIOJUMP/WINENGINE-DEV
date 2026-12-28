#include "FrameExporter.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

namespace wintools {
namespace {

bool fail(std::string* error, const std::string& message) {
    if (error) {
        *error = message;
    }
    return false;
}

} // namespace

bool exportFramesAsPng(
    const sf::Image& spritesheet,
    const std::vector<sf::IntRect>& frames,
    const std::filesystem::path& selectedPngPath,
    std::vector<std::filesystem::path>* writtenFiles,
    std::string* error) {
    if (writtenFiles) {
        writtenFiles->clear();
    }
    if (frames.empty()) {
        return fail(error, "cut the spritesheet before exporting frames");
    }
    const sf::Vector2u sheetSize = spritesheet.getSize();
    if (sheetSize.x == 0 || sheetSize.y == 0) {
        return fail(error, "spritesheet image is empty");
    }
    if (selectedPngPath.filename().empty()) {
        return fail(error, "choose an output filename");
    }

    std::string extension = selectedPngPath.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char value) { return static_cast<char>(std::tolower(value)); });
    if (!extension.empty() && extension != ".png") {
        return fail(error, "frame export filename must use the .png extension");
    }

    const std::filesystem::path outputDirectory =
        selectedPngPath.has_parent_path() ? selectedPngPath.parent_path() : ".";
    std::error_code filesystemError;
    if (!std::filesystem::is_directory(outputDirectory, filesystemError) || filesystemError) {
        return fail(error, "export folder does not exist: " + outputDirectory.u8string());
    }

    const std::string prefix = selectedPngPath.stem().u8string();
    std::vector<std::filesystem::path> outputPaths;
    outputPaths.reserve(frames.size());
    for (std::size_t index = 0; index < frames.size(); ++index) {
        const sf::IntRect& frame = frames[index];
        if (frame.position.x < 0 || frame.position.y < 0 ||
            frame.size.x <= 0 || frame.size.y <= 0 ||
            static_cast<unsigned int>(frame.position.x) > sheetSize.x ||
            static_cast<unsigned int>(frame.position.y) > sheetSize.y ||
            static_cast<unsigned int>(frame.size.x) > sheetSize.x -
                static_cast<unsigned int>(frame.position.x) ||
            static_cast<unsigned int>(frame.size.y) > sheetSize.y -
                static_cast<unsigned int>(frame.position.y)) {
            return fail(error, "frame " + std::to_string(index) +
                               " is outside the spritesheet bounds");
        }

        std::ostringstream fileName;
        fileName << prefix << '_' << std::setfill('0') << std::setw(3) << index << ".png";
        outputPaths.push_back(outputDirectory / std::filesystem::u8path(fileName.str()));
    }

    for (const auto& outputPath : outputPaths) {
        filesystemError.clear();
        if (std::filesystem::exists(outputPath, filesystemError) || filesystemError) {
            return fail(error, "refusing to overwrite existing frame: " + outputPath.u8string());
        }
    }

    for (std::size_t index = 0; index < frames.size(); ++index) {
        const sf::IntRect& rect = frames[index];
        sf::Image outputImage(
            {static_cast<unsigned int>(rect.size.x), static_cast<unsigned int>(rect.size.y)},
            sf::Color::Transparent);
        if (!outputImage.copy(
                spritesheet,
                {0u, 0u},
                sf::IntRect(rect.position, rect.size)) ||
            !outputImage.saveToFile(outputPaths[index])) {
            if (writtenFiles) {
                *writtenFiles = std::vector<std::filesystem::path>(
                    outputPaths.begin(), outputPaths.begin() + static_cast<std::ptrdiff_t>(index));
            }
            return fail(error, "could not write frame PNG: " + outputPaths[index].u8string());
        }
        if (writtenFiles) {
            writtenFiles->push_back(outputPaths[index]);
        }
    }
    return true;
}

} // namespace wintools
