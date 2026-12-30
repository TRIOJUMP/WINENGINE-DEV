// win/Resources/ResourceManager.hpp
#pragma once

#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <TGUI/TGUI.hpp>
#include <TGUI/Backend/SFML-Graphics.hpp>
#include <tmxlite/Map.hpp>
#include <tmxlite/TileLayer.hpp>
#include <SimpleIni.h>
#include <nlohmann/json.hpp>

#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include <functional>
#include <mutex>
#include <shared_mutex>
#include <any>
#include <chrono>
#include <future>
#include <queue>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <filesystem>

namespace fs = std::filesystem;

namespace win {

class AudioManager;
namespace Video { class VideoManager; }

enum class ResourceType {
    Texture, Font, SoundBuffer, Music, AudioEngineSound, AudioEngineMusic,
    Image, Shader, ShaderVert, ShaderFrag, INI, Map, JSON, Tileset, Animation,
    ParticleConfig, Dialogue, Quest, Achievement, Character, TGUIFont, TGUITexture, Custom,
    Video   // ajoute en fin : les valeurs existantes ne changent pas
};

struct ResourceInfo {
    std::string name;
    ResourceType type = ResourceType::Custom;
    std::string filePath;
    std::chrono::system_clock::time_point loadTime;
    std::chrono::system_clock::time_point lastUsed;
    size_t sizeBytes = 0;
    int refCount = 0;
    bool persistent = false;
    bool compressed = false;
    std::string checksum;
    std::vector<std::string> tags;
    std::any userData;
};

struct LoadOptions {
    bool async = false;
    bool persistent = false;
    bool compressInMemory = false;
    int priority = 0;
    std::string group = "default";
    std::vector<std::string> tags;
    std::function<void(float)> onProgress;
    std::function<void()> onComplete;
    std::function<void(const std::string&)> onError;
};

struct PendingResource {
    std::string name;
    std::string path;
    ResourceType type;
    LoadOptions options;
    bool loaded = false;
    std::chrono::steady_clock::time_point addedAt;
};

class ResourceManager {
public:
    struct BatchItem {
        std::string name;
        std::string path;
        ResourceType type;
        LoadOptions options;
    };
    using ProgressCallback = std::function<void(int loaded, int total, const std::string& current)>;

private:
    std::unordered_map<std::string, sf::Texture> m_textures;
    std::unordered_map<std::string, sf::Font> m_fonts;
    std::unordered_map<std::string, sf::SoundBuffer> m_soundBuffers;
    std::unordered_map<std::string, sf::Music> m_musics;
    std::unordered_map<std::string, sf::Image> m_images;
    std::unordered_map<std::string, sf::Shader> m_shaders;
    std::unordered_map<std::string, sf::Shader> m_shaderVerts;
    std::unordered_map<std::string, sf::Shader> m_shaderFrags;
    std::unordered_map<std::string, std::unique_ptr<CSimpleIniA>> m_iniFiles;
    std::unordered_map<std::string, nlohmann::json> m_jsonFiles;
    std::unordered_map<std::string, tgui::Font> m_tguiFonts;
    std::unordered_map<std::string, tgui::Texture> m_tguiTextures;

    struct MapData {
        tmx::Map map;
        std::vector<sf::VertexArray> layers;
        std::vector<sf::Texture> tilesets;
        sf::Vector2f position = {0.f, 0.f};
        sf::Vector2f scale = {1.f, 1.f};
    };
    std::unordered_map<std::string, MapData> m_maps;
    std::unordered_map<std::string, std::any> m_customResources;

    std::unordered_map<std::string, ResourceInfo> m_infos;
    std::unordered_map<std::string, std::vector<std::string>> m_groups;
    std::unordered_map<std::string, std::vector<std::string>> m_tags;

    std::unordered_map<std::string, std::string> m_alias;
    std::unordered_map<ResourceType, std::string> m_defaultPaths;
    std::unordered_map<std::string, std::chrono::steady_clock::time_point> m_lastAccess;

    std::string m_cacheDirectory = "cache/";
    bool m_cacheEnabled = false;

    struct AsyncTask {
        std::string name;
        std::string path;
        ResourceType type;
        LoadOptions options;
        std::function<void()> loader;
    };
    std::queue<AsyncTask> m_asyncQueue;
    std::vector<std::thread> m_asyncWorkers;
    std::atomic<bool> m_asyncRunning{true};
    size_t m_asyncActiveCount = 0;
    std::mutex m_asyncMutex;
    std::condition_variable m_asyncCV;

    struct Stats {
        size_t totalMemoryBytes = 0;
        size_t totalLoads = 0;
        size_t cacheHits = 0;
        size_t cacheMisses = 0;
        std::chrono::steady_clock::time_point startTime;
    } m_stats;

    mutable std::shared_mutex m_mutex;

    std::function<void(const std::string&, ResourceType)> m_onLoad;
    std::function<void(const std::string&, ResourceType)> m_onUnload;
    std::function<void(const std::string&, float)> m_onProgress;
    std::function<void(const std::string&, const std::string&)> m_onError;

    std::vector<PendingResource> m_pendingResources;
    mutable std::mutex m_pendingMutex;

    struct LoadProgress {
        std::atomic<int> totalItems{0};
        std::atomic<int> loadedItems{0};
        std::atomic<int> failedItems{0};
        std::string currentFile;
        std::chrono::steady_clock::time_point startTime;
    };
    LoadProgress m_loadProgress;
    mutable std::mutex m_loadProgressMutex;

    AudioManager* m_audioManager = nullptr;
    Video::VideoManager* m_videoManager = nullptr;
    std::weak_ptr<int> m_videoAlive;          // vide si le VideoManager a ete detruit
    Video::VideoManager* videoManager() const { return m_videoAlive.expired() ? nullptr : m_videoManager; }

    std::string resolveAliasUnlocked(const std::string& name) const;
    void updateResourceInfo(const std::string& name, ResourceType type, const std::string& path, size_t size);
    void updateAccessTime(const std::string& name);
    bool loadFromCache(const std::string& name, const std::string& path, std::vector<char>& out);
    void saveToCache(const std::string& name, const std::string& path, const std::vector<char>& data);
    std::string getCachePath(const std::string& name) const;
    std::string computeChecksum(const std::string& path) const;
    void asyncWorker();

public:
    ResourceManager();
    ~ResourceManager();

    void init(const std::string& cacheDirectory = "cache/", bool enableCache = false);
    void shutdown();
    void setDefaultPath(ResourceType type, const std::string& path);
    void setCacheEnabled(bool enabled) { m_cacheEnabled = enabled; }
    void setCacheDirectory(const std::string& dir) { m_cacheDirectory = dir; }
    void setAudioManager(AudioManager* am) { m_audioManager = am; }
    void setVideoManager(Video::VideoManager* vm);

    // La video est chargee DANS le VideoManager, sous le meme nom (comme l'audio).
    // Thread principal uniquement (cree une texture).
    bool loadVideo(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool hasVideo(const std::string& name) const;
    void registerVideo(const std::string& name, const std::string& path, const LoadOptions& options = {});

    bool loadTexture(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadFont(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadSoundBuffer(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadMusic(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadImage(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadShader(const std::string& name, const std::string& vertPath, const std::string& fragPath, const LoadOptions& options = {});
    bool loadShaderVert(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadShaderFrag(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadINI(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadJSON(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadMap(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadTGUIFont(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadTGUITexture(const std::string& name, const std::string& filePath, const LoadOptions& options = {});

    bool loadTextureFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options = {});
    bool loadFontFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options = {});
    bool loadSoundFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options = {});

    bool loadAudioEngineSound(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    bool loadAudioEngineMusic(const std::string& name, const std::string& filePath, const LoadOptions& options = {});

    bool loadBatch(const std::vector<BatchItem>& items, ProgressCallback onProgress = nullptr);
    bool loadDirectory(const std::string& directory, ResourceType type, const LoadOptions& options = {});
    bool loadFromManifest(const std::string& manifestPath);

    std::future<bool> loadTextureAsync(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    std::future<bool> loadFontAsync(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    std::future<bool> loadSoundAsync(const std::string& name, const std::string& filePath, const LoadOptions& options = {});
    void waitForAsync();
    void cancelAsync();

    void setAlias(const std::string& alias, const std::string& realName);
    void removeAlias(const std::string& alias);
    bool loadWithAlias(const std::string& alias, const std::string& filePath, ResourceType type);

    sf::Texture& getTexture(const std::string& name);
    sf::Font& getFont(const std::string& name);
    sf::SoundBuffer& getSoundBuffer(const std::string& name);
    sf::Music& getMusic(const std::string& name);
    sf::Image& getImage(const std::string& name);
    sf::Shader& getShader(const std::string& name);
    sf::Shader& getShaderVert(const std::string& name);
    sf::Shader& getShaderFrag(const std::string& name);
    CSimpleIniA* getINI(const std::string& name);
    nlohmann::json& getJSON(const std::string& name);
    tgui::Font& getTGUIFont(const std::string& name);
    tgui::Texture& getTGUITexture(const std::string& name);

    template<typename T>
    T& getCustom(const std::string& name) {
        std::shared_lock lock(m_mutex);
        std::string realName = resolveAliasUnlocked(name);
        return std::any_cast<T&>(m_customResources.at(realName));
    }

    bool hasTexture(const std::string& name) const;
    bool hasFont(const std::string& name) const;
    bool hasSoundBuffer(const std::string& name) const;
    bool hasMusic(const std::string& name) const;
    bool hasImage(const std::string& name) const;
    bool hasShader(const std::string& name) const;
    bool hasINI(const std::string& name) const;
    bool hasJSON(const std::string& name) const;
    bool hasMap(const std::string& name) const;
    bool hasTGUIFont(const std::string& name) const;
    bool hasTGUITexture(const std::string& name) const;
    bool has(const std::string& name) const;
    bool hasAlias(const std::string& alias) const;

    void unload(const std::string& name);
    void unloadByType(ResourceType type);
    void unloadByTag(const std::string& tag);
    void unloadByGroup(const std::string& group);
    void unloadUnused();
    void unloadAll();
    void clearCache();

    void addToGroup(const std::string& group, const std::string& resource);
    void removeFromGroup(const std::string& group, const std::string& resource);
    std::vector<std::string> getGroup(const std::string& group) const;
    void addTag(const std::string& resource, const std::string& tag);
    void removeTag(const std::string& resource, const std::string& tag);
    std::vector<std::string> getByTag(const std::string& tag) const;

    void setPersistent(const std::string& name, bool persistent);
    bool isPersistent(const std::string& name) const;
    void makeAllPersistent();
    void makeNonePersistent();

    ResourceInfo getInfo(const std::string& name) const;
    std::vector<std::string> getAllNames() const;
    std::vector<ResourceInfo> getAllInfos() const;
    size_t getMemoryUsage() const;
    size_t getResourceCount() const;
    size_t getResourceCount(ResourceType type) const;
    const Stats& getStats() const { return m_stats; }

    void renderMap(const std::string& name, sf::RenderWindow& window);
    void setMapPosition(const std::string& name, float x, float y);
    void setMapScale(const std::string& name, float x, float y);

    void onLoad(std::function<void(const std::string&, ResourceType)> callback) { m_onLoad = callback; }
    void onUnload(std::function<void(const std::string&, ResourceType)> callback) { m_onUnload = callback; }
    void onProgress(std::function<void(const std::string&, float)> callback) { m_onProgress = callback; }
    void onError(std::function<void(const std::string&, const std::string&)> callback) { m_onError = callback; }

    bool createDirectory(const std::string& path);
    bool createFile(const std::string& path, const std::string& content);
    bool createFileBinary(const std::string& path, const std::vector<char>& data);
    bool createFileBinary(const std::string& path, const void* data, size_t size);
    bool copyFile(const std::string& source, const std::string& destination);
    bool moveFile(const std::string& source, const std::string& destination);
    bool deleteFile(const std::string& path);
    bool deleteDirectory(const std::string& path);
    bool fileExists(const std::string& path) const;
    bool directoryExists(const std::string& path) const;
    std::string readFile(const std::string& path) const;
    std::vector<char> readFileBinary(const std::string& path) const;
    std::vector<std::string> listFiles(const std::string& directory, const std::string& extension = "") const;
    std::vector<std::string> listDirectories(const std::string& directory) const;
    std::string getFileName(const std::string& path) const;
    std::string getFileStem(const std::string& path) const;
    std::string getFileExtension(const std::string& path) const;
    std::string getFileDirectory(const std::string& path) const;
    std::string getAbsolutePath(const std::string& path) const;
    size_t getFileSize(const std::string& path) const;
    std::string getTempDirectory() const;
    std::string getCurrentDirectory() const;
    bool setCurrentDirectory(const std::string& path);
    std::string generateTempFileName(const std::string& prefix = "temp", const std::string& extension = "");

    void printStats() const;
    void printResources() const;
    void dumpToFile(const std::string& filePath) const;
    bool loadFromDump(const std::string& filePath);
    std::string getResourcePath(const std::string& name) const;

    nlohmann::json serializeState() const;
    bool deserializeState(const nlohmann::json& j);
    bool saveState(const std::string& filePath) const;
    bool loadState(const std::string& filePath);

    bool reload(const std::string& name);
    int reloadAll();
    int reloadByType(ResourceType type);
    void watchFile(const std::string& path, std::function<void()> callback);
    void updateFileWatcher(float dt);

    std::unordered_map<std::string, sf::Texture>& getAllTextures() { return m_textures; }
    std::unordered_map<std::string, sf::Font>& getAllFonts() { return m_fonts; }
    std::unordered_map<std::string, sf::SoundBuffer>& getAllSoundBuffers() { return m_soundBuffers; }
    std::unordered_map<std::string, sf::Image>& getAllImages() { return m_images; }
    std::unordered_map<std::string, sf::Music>& getAllMusics() { return m_musics; }
    std::unordered_map<std::string, sf::Shader>& getAllShaders() { return m_shaders; }
    std::unordered_map<std::string, std::unique_ptr<CSimpleIniA>>& getAllINIs() { return m_iniFiles; }
    std::unordered_map<std::string, nlohmann::json>& getAllJSONs() { return m_jsonFiles; }
    std::unordered_map<std::string, tgui::Font>& getAllTGUIFonts() { return m_tguiFonts; }
    std::unordered_map<std::string, tgui::Texture>& getAllTGUITextures() { return m_tguiTextures; }

    void registerTexture(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerFont(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerSound(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerMusic(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerAudioEngineSound(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerAudioEngineMusic(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerMap(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerJSON(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerTGUIFont(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerTGUITexture(const std::string& name, const std::string& path, const LoadOptions& options = {});
    void registerResource(const std::string& name, const std::string& path, ResourceType type, const LoadOptions& options = {});

    int loadAllPending(bool async = false);
    std::future<int> loadAllPendingAsync();
    void clearPending();

    float getLoadingProgress() const;
    std::string getCurrentLoadingFile() const;
    int getLoadedCount() const;
    int getTotalPendingCount() const;
    int getFailedCount() const;
    bool isAllLoaded() const;
};

} // namespace win