#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace win::tools {

enum class WinToolsFileDialogKind {
    OpenAnimation,
    SaveAnimationAs,
    OpenTiledMap,
    OpenEntity,
    SaveEntityAs,
    OpenCharacter,
    SaveCharacterAs,
    OpenAudioFile,
    OpenAudioBank,
    SaveAudioBankAs,
    OpenParticleFile,
    SaveParticleFileAs,
    OpenImageFile,
    SavePackedSheet,
    OpenPalette,
    SavePaletteAs,
    OpenCutterJson,
    SaveCutterJson,
    SaveAudioFileAs,
    OpenLayoutFile,
    SaveLayoutFileAs,
    OpenDataStudioFile,
    SaveDataStudioFileAs
};

struct WinToolsFileDialogRequest {
    WinToolsFileDialogKind kind;
    std::filesystem::path initialPath;
};

using WinToolsFileDialogProvider = std::function<
    std::optional<std::filesystem::path>(
        const WinToolsFileDialogRequest&, std::string*)>;

template <typename SelectionHandler>
bool chooseAndHandleFile(
    const WinToolsFileDialogProvider& provider,
    const WinToolsFileDialogRequest& request,
    SelectionHandler&& handleSelection,
    std::string* error = nullptr) {
    if (error) {
        error->clear();
    }
    if (!provider) {
        if (error) {
            *error = "File picker is unavailable";
        }
        return false;
    }

    std::string dialogError;
    const auto selectedPath = provider(request, &dialogError);
    if (!selectedPath) {
        if (error) {
            *error = std::move(dialogError);
        }
        return false;
    }
    return std::forward<SelectionHandler>(handleSelection)(*selectedPath, error);
}

} // namespace win::tools
