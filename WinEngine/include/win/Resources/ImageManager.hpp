// win/Resources/ImageManager.hpp
#pragma once

#include <SFML/Graphics.hpp>
#include "win/Utils/EventBus.hpp"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <mutex>
#include <filesystem>
#include <algorithm>

namespace win {

class ResourceManager;
class SaveManager;

// =========================================================
// ÉVÉNEMENTS PUBLIÉS SUR L'EVENTBUS
// (doivent hériter de win::Event pour être compatibles avec publish<T>)
// =========================================================
struct ImageCapturedEvent : public Event {
    std::string name;
    unsigned int width = 0;
    unsigned int height = 0;
    bool isScreenshot = false;

    std::string getName() const override { return "ImageCapturedEvent"; }
};

struct ImageLoadedEvent : public Event {
    std::string name;
    std::string path;
    bool success = false;

    std::string getName() const override { return "ImageLoadedEvent"; }
};

struct ThumbnailReadyEvent : public Event {
    std::string ownerSystem;
    std::string base64Data;
    int slot = -1;

    std::string getName() const override { return "ThumbnailReadyEvent"; }
};

// =========================================================
// IMAGE MANAGER
// =========================================================
class ImageManager {
public:
    static ImageManager& instance() {
        static ImageManager inst;
        return inst;
    }

    // ---------------------------------------------------
    // CONNEXIONS AUX AUTRES SYSTÈMES
    // ---------------------------------------------------
    void setEventBus(EventBus& bus) { m_eventBus = &bus; }
    void setResourceManager(ResourceManager& res) { m_res = &res; }
    void setSaveManager(SaveManager& save) { m_save = &save; }

    // ---------------------------------------------------
    // CAPTURE D'ÉCRAN
    // ---------------------------------------------------
    bool captureScreenshot(sf::RenderWindow& window, const std::string& registerAs = "lastScreenshot") {
        sf::Vector2u size = window.getSize();
        if (size.x == 0 || size.y == 0) return false;

        sf::Texture tex;
        if (!tex.resize(size)) return false;
        tex.update(window);

        storeTexture(registerAs, tex);
        publishCaptured(registerAs, size.x, size.y, true);
        return true;
    }

    bool captureFromRenderTexture(const sf::RenderTexture& source, const std::string& registerAs) {
        sf::Image img = source.getTexture().copyToImage();
        sf::Texture tex;
        if (!tex.loadFromImage(img)) return false;

        storeTexture(registerAs, tex);
        publishCaptured(registerAs, tex.getSize().x, tex.getSize().y, true);
        return true;
    }

    // ---------------------------------------------------
    // MINIATURES (pour les slots de sauvegarde)
    // ---------------------------------------------------
    bool makeThumbnail(const std::string& sourceName, const std::string& thumbName,
                        unsigned int maxWidth = 320, unsigned int maxHeight = 180) {
        auto it = m_textures.find(sourceName);
        if (it == m_textures.end()) return false;

        sf::Image src = it->second.copyToImage();
        sf::Vector2u srcSize = src.getSize();
        if (srcSize.x == 0 || srcSize.y == 0) return false;

        float scale = std::min(static_cast<float>(maxWidth) / srcSize.x,
                                static_cast<float>(maxHeight) / srcSize.y);
        unsigned int newW = std::max(1u, static_cast<unsigned int>(srcSize.x * scale));
        unsigned int newH = std::max(1u, static_cast<unsigned int>(srcSize.y * scale));

        sf::Texture fullTex;
        if (!fullTex.loadFromImage(src)) return false;

        sf::RenderTexture rt;
        if (!rt.resize({newW, newH})) return false;
        rt.clear();
        sf::Sprite sprite(fullTex);
        sprite.setScale({static_cast<float>(newW) / srcSize.x, static_cast<float>(newH) / srcSize.y});
        rt.draw(sprite);
        rt.display();

        sf::Texture thumbTex;
        if (!thumbTex.loadFromImage(rt.getTexture().copyToImage())) return false;

        storeTexture(thumbName, thumbTex);
        return true;
    }

    // ---------------------------------------------------
    // ENCODAGE / DÉCODAGE BASE64 (via OpenSSL, déjà lié au moteur)
    // ---------------------------------------------------
    std::string textureToBase64(const std::string& textureName, const std::string& format = "png") const {
        auto it = m_textures.find(textureName);
        if (it == m_textures.end()) return "";
        return imageToBase64(it->second.copyToImage(), format);
    }

    // SFML 3.1 : sf::Image::saveToMemory(std::string_view) -> std::optional<std::vector<unsigned char>>
    std::string imageToBase64(const sf::Image& img, const std::string& format = "png") const {
        std::optional<std::vector<std::uint8_t>> buffer = img.saveToMemory(format);
        if (!buffer.has_value()) return "";
        return encodeBase64(buffer.value());
    }

    bool base64ToTexture(const std::string& base64Data, sf::Texture& outTexture) const {
        std::vector<unsigned char> decoded;
        if (!decodeBase64(base64Data, decoded)) return false;
        return outTexture.loadFromMemory(decoded.data(), decoded.size());
    }

    // ---------------------------------------------------
    // SAUVEGARDE / CHARGEMENT DISQUE
    // ---------------------------------------------------
    bool saveTextureToFile(const std::string& textureName, const std::string& path) const {
        auto it = m_textures.find(textureName);
        if (it == m_textures.end()) return false;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        return it->second.copyToImage().saveToFile(path);
    }

    bool loadTextureFromFile(const std::string& path, const std::string& registerAs) {
        sf::Texture tex;
        bool ok = tex.loadFromFile(path);
        if (ok) storeTexture(registerAs, tex);
        publishLoaded(registerAs, path, ok);
        return ok;
    }

    // ---------------------------------------------------
    // ACCÈS AUX TEXTURES GÉRÉES PAR CE MANAGER
    // ---------------------------------------------------
    sf::Texture& getTexture(const std::string& name) { return m_textures.at(name); }
    bool hasTexture(const std::string& name) const { return m_textures.find(name) != m_textures.end(); }
    void removeTexture(const std::string& name) { m_textures.erase(name); }

    // ---------------------------------------------------
    // INTÉGRATION DIRECTE AVEC SaveManager
    // ---------------------------------------------------
    bool captureAndSetSaveThumbnail(sf::RenderWindow& window, int slot = -1) {
        if (!captureScreenshot(window, "saveThumbnail_tmp")) return false;

        std::string b64 = textureToBase64("saveThumbnail_tmp");
        if (b64.empty()) return false;

        if (m_save) {
            setSaveManagerThumbnail(b64);
        }

        ThumbnailReadyEvent ev;
        ev.ownerSystem = "ImageManager";
        ev.base64Data = b64;
        ev.slot = slot;
        publishThumbnail(ev);
        return true;
    }

private:
    ImageManager() = default;

    void storeTexture(const std::string& name, const sf::Texture& tex) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_textures[name] = tex;
    }

    void publishCaptured(const std::string& name, unsigned int w, unsigned int h, bool isScreenshot);
    void publishLoaded(const std::string& name, const std::string& path, bool success);
    void publishThumbnail(const ThumbnailReadyEvent& ev);
    void setSaveManagerThumbnail(const std::string& base64Data);

    static std::string encodeBase64(const std::vector<std::uint8_t>& data);
    static bool decodeBase64(const std::string& base64Data, std::vector<unsigned char>& out);

    std::unordered_map<std::string, sf::Texture> m_textures;
    mutable std::mutex m_mutex;

    EventBus* m_eventBus = nullptr;
    ResourceManager* m_res = nullptr;
    SaveManager* m_save = nullptr;
};

} // namespace win
