// win/Resources/ImageManager.cpp
#include "win/Resources/ImageManager.hpp"
#include "win/Utils/SaveManager.hpp"
#include <openssl/evp.h>

namespace win {

void ImageManager::publishCaptured(const std::string& name, unsigned int w, unsigned int h, bool isScreenshot) {
    if (!m_eventBus) return;
    ImageCapturedEvent ev;
    ev.name = name;
    ev.width = w;
    ev.height = h;
    ev.isScreenshot = isScreenshot;
    m_eventBus->publish(ev);
}

void ImageManager::publishLoaded(const std::string& name, const std::string& path, bool success) {
    if (!m_eventBus) return;
    ImageLoadedEvent ev;
    ev.name = name;
    ev.path = path;
    ev.success = success;
    m_eventBus->publish(ev);
}

void ImageManager::publishThumbnail(const ThumbnailReadyEvent& ev) {
    if (!m_eventBus) return;
    m_eventBus->publish(ev);
}

void ImageManager::setSaveManagerThumbnail(const std::string& base64Data) {
    if (m_save) m_save->setThumbnail(base64Data);
}

std::string ImageManager::encodeBase64(const std::vector<std::uint8_t>& data) {
    if (data.empty()) return "";
    std::vector<char> encoded(((data.size() + 2) / 3) * 4 + 1);
    int len = EVP_EncodeBlock(
        reinterpret_cast<unsigned char*>(encoded.data()),
        data.data(),
        static_cast<int>(data.size())
    );
    return std::string(encoded.data(), len);
}

bool ImageManager::decodeBase64(const std::string& base64Data, std::vector<unsigned char>& out) {
    if (base64Data.empty()) return false;

    out.resize(base64Data.size());
    int len = EVP_DecodeBlock(
        out.data(),
        reinterpret_cast<const unsigned char*>(base64Data.data()),
        static_cast<int>(base64Data.size())
    );
    if (len <= 0) return false;

    int padding = 0;
    if (base64Data.size() >= 1 && base64Data[base64Data.size() - 1] == '=') padding++;
    if (base64Data.size() >= 2 && base64Data[base64Data.size() - 2] == '=') padding++;
    len -= padding;
    if (len <= 0) return false;

    out.resize(static_cast<size_t>(len));
    return true;
}

} // namespace win
