#include "FontLoader.hpp"

#include <array>
#include <filesystem>

namespace kronos {

bool loadGameFont(sf::Font& font) {
    const std::array<const char*, 12> candidates = {
        "assets/font.ttf",
        "assets/fonts/font.ttf",
        "C:/Windows/Fonts/segoeuib.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arialbd.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/bahnschrift.ttf",
        "C:/Windows/Fonts/tahomabd.ttf",
        "C:/Windows/Fonts/consolab.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSansBold.ttf"
    };

    for (const char* path : candidates) {
        if (std::filesystem::exists(path) && font.openFromFile(path)) {
            return true;
        }
    }
    return false;
}

} // namespace kronos
