// win/Resources/ResourceManager.cpp
#include "win/Resources/ResourceManager.hpp"
#include "win/Video/VideoSystem.hpp"
#include "win/Audio/AudioManager.hpp"
#include <zstd.h>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <random>
#include <chrono>
#include <iostream>
#include <algorithm>
#include <utility>

namespace win {

namespace {
template<typename Callback, typename... Args>
void invokeAndUnlock(std::unique_lock<std::shared_mutex>& lock,
                     const Callback& callback, Args&&... args) {
    auto callbackCopy = callback;
    lock.unlock();
    if (callbackCopy) callbackCopy(std::forward<Args>(args)...);
}
} // namespace

ResourceManager::ResourceManager() {
    m_stats.startTime = std::chrono::steady_clock::now();
}

ResourceManager::~ResourceManager() {
    shutdown();
}

void ResourceManager::init(const std::string& cacheDirectory, bool enableCache) {
    m_cacheDirectory = cacheDirectory;
    m_cacheEnabled = enableCache;

    if (enableCache && !fs::exists(cacheDirectory)) {
        fs::create_directories(cacheDirectory);
    }

    m_asyncRunning = true;
    unsigned int threadCount = std::max(1u, std::thread::hardware_concurrency());
    for (unsigned int i = 0; i < threadCount; i++) {
        m_asyncWorkers.emplace_back(&ResourceManager::asyncWorker, this);
    }
}

void ResourceManager::shutdown() {
    m_asyncRunning = false;
    m_asyncCV.notify_all();
    for (auto& worker : m_asyncWorkers) {
        if (worker.joinable()) worker.join();
    }
    m_asyncWorkers.clear();
    unloadAll();
}

void ResourceManager::setDefaultPath(ResourceType type, const std::string& path) {
    std::unique_lock lock(m_mutex);
    m_defaultPaths[type] = path;
}

std::string ResourceManager::resolveAliasUnlocked(const std::string& name) const {
    auto it = m_alias.find(name);
    return it != m_alias.end() ? it->second : name;
}

std::string ResourceManager::computeChecksum(const std::string& path) const {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return "";

    std::vector<char> buffer(65536);
    size_t hash = 0;

    while (file.read(buffer.data(), buffer.size()) || file.gcount() > 0) {
        std::streamsize count = file.gcount();
        for (std::streamsize i = 0; i < count; i++) {
            hash ^= (hash << 5) + static_cast<unsigned char>(buffer[i]);
        }
    }

    std::stringstream ss;
    ss << std::hex << hash;
    return ss.str();
}

std::string ResourceManager::getCachePath(const std::string& name) const {
    return (fs::path(m_cacheDirectory) / (name + ".cache")).string();
}

bool ResourceManager::loadFromCache(const std::string& name, const std::string& path, std::vector<char>& out) {
    if (!m_cacheEnabled) return false;

    std::string cachePath = getCachePath(name);
    if (!fs::exists(cachePath)) return false;

    std::string currentChecksum = computeChecksum(path);
    std::ifstream cache(cachePath, std::ios::binary);
    if (!cache.is_open()) return false;

    std::string storedChecksum;
    std::getline(cache, storedChecksum);

    if (storedChecksum != currentChecksum) {
        return false;
    }

    size_t size = 0;
    cache.read(reinterpret_cast<char*>(&size), sizeof(size));
    if (!cache || size == 0) return false;

    out.resize(size);
    cache.read(out.data(), size);
    if (!cache) return false;

    m_stats.cacheHits++;
    return true;
}

void ResourceManager::saveToCache(const std::string& name, const std::string& path, const std::vector<char>& data) {
    if (!m_cacheEnabled || data.empty()) return;

    if (!fs::exists(m_cacheDirectory)) {
        fs::create_directories(m_cacheDirectory);
    }

    std::string cachePath = getCachePath(name);
    std::ofstream cache(cachePath, std::ios::binary);
    if (!cache.is_open()) return;

    std::string checksum = computeChecksum(path);
    cache << checksum << "\n";

    size_t size = data.size();
    cache.write(reinterpret_cast<const char*>(&size), sizeof(size));
    cache.write(data.data(), size);

    m_stats.cacheMisses++;
}

void ResourceManager::updateResourceInfo(const std::string& name, ResourceType type, const std::string& path, size_t size) {
    ResourceInfo info;
    info.name = name;
    info.type = type;
    info.filePath = path;
    info.loadTime = std::chrono::system_clock::now();
    info.lastUsed = info.loadTime;
    info.sizeBytes = size;
    info.refCount = 0;
    info.persistent = false;
    info.compressed = false;
    m_infos[name] = info;
    m_stats.totalMemoryBytes += size;
    m_stats.totalLoads++;
}

void ResourceManager::updateAccessTime(const std::string& name) {
    auto it = m_infos.find(name);
    if (it != m_infos.end()) {
        it->second.lastUsed = std::chrono::system_clock::now();
        it->second.refCount++;
    }
}

bool ResourceManager::createDirectory(const std::string& path) {
    try {
        if (fs::exists(path)) return fs::is_directory(path);
        return fs::create_directories(path);
    } catch (const std::exception& e) {
        if (m_onError) m_onError(path, std::string("Failed to create directory: ") + e.what());
        return false;
    }
}

bool ResourceManager::createFile(const std::string& path, const std::string& content) {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << content;
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(path, std::string("Failed to create file: ") + e.what());
        return false;
    }
}

bool ResourceManager::createFileBinary(const std::string& path, const std::vector<char>& data) {
    try {
        std::ofstream file(path, std::ios::binary);
        if (!file.is_open()) return false;
        file.write(data.data(), data.size());
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(path, std::string("Failed to create binary file: ") + e.what());
        return false;
    }
}

bool ResourceManager::createFileBinary(const std::string& path, const void* data, size_t size) {
    try {
        std::ofstream file(path, std::ios::binary);
        if (!file.is_open()) return false;
        file.write(reinterpret_cast<const char*>(data), size);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(path, std::string("Failed to create binary file: ") + e.what());
        return false;
    }
}

bool ResourceManager::copyFile(const std::string& source, const std::string& destination) {
    try {
        fs::copy(source, destination, fs::copy_options::overwrite_existing);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(source, std::string("Failed to copy file: ") + e.what());
        return false;
    }
}

bool ResourceManager::moveFile(const std::string& source, const std::string& destination) {
    try {
        fs::rename(source, destination);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(source, std::string("Failed to move file: ") + e.what());
        return false;
    }
}

bool ResourceManager::deleteFile(const std::string& path) {
    try {
        return fs::remove(path);
    } catch (const std::exception& e) {
        if (m_onError) m_onError(path, std::string("Failed to delete file: ") + e.what());
        return false;
    }
}

bool ResourceManager::deleteDirectory(const std::string& path) {
    try {
        return fs::remove_all(path) > 0;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(path, std::string("Failed to delete directory: ") + e.what());
        return false;
    }
}

bool ResourceManager::fileExists(const std::string& path) const { return fs::exists(path) && fs::is_regular_file(path); }
bool ResourceManager::directoryExists(const std::string& path) const { return fs::exists(path) && fs::is_directory(path); }

std::string ResourceManager::readFile(const std::string& path) const {
    std::ifstream file(path);
    if (!file.is_open()) return "";
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

std::vector<char> ResourceManager::readFileBinary(const std::string& path) const {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return {};
    file.seekg(0, std::ios::end);
    size_t size = static_cast<size_t>(file.tellg());
    file.seekg(0, std::ios::beg);
    std::vector<char> buffer(size);
    file.read(buffer.data(), size);
    return buffer;
}

std::vector<std::string> ResourceManager::listFiles(const std::string& directory, const std::string& extension) const {
    std::vector<std::string> files;
    if (!fs::exists(directory) || !fs::is_directory(directory)) return files;
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (!entry.is_regular_file()) continue;
        if (!extension.empty() && entry.path().extension() != extension) continue;
        files.push_back(entry.path().string());
    }
    return files;
}

std::vector<std::string> ResourceManager::listDirectories(const std::string& directory) const {
    std::vector<std::string> dirs;
    if (!fs::exists(directory) || !fs::is_directory(directory)) return dirs;
    for (const auto& entry : fs::directory_iterator(directory)) {
        if (entry.is_directory()) dirs.push_back(entry.path().string());
    }
    return dirs;
}

std::string ResourceManager::getFileName(const std::string& path) const { return fs::path(path).filename().string(); }
std::string ResourceManager::getFileStem(const std::string& path) const { return fs::path(path).stem().string(); }
std::string ResourceManager::getFileExtension(const std::string& path) const { return fs::path(path).extension().string(); }
std::string ResourceManager::getFileDirectory(const std::string& path) const { return fs::path(path).parent_path().string(); }
std::string ResourceManager::getAbsolutePath(const std::string& path) const { return fs::absolute(path).string(); }
size_t ResourceManager::getFileSize(const std::string& path) const {
    if (!fs::exists(path) || !fs::is_regular_file(path)) return 0;
    return fs::file_size(path);
}

std::string ResourceManager::getTempDirectory() const { return fs::temp_directory_path().string(); }
std::string ResourceManager::getCurrentDirectory() const { return fs::current_path().string(); }
bool ResourceManager::setCurrentDirectory(const std::string& path) {
    try {
        fs::current_path(path);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(path, std::string("Failed to set current directory: ") + e.what());
        return false;
    }
}

std::string ResourceManager::generateTempFileName(const std::string& prefix, const std::string& extension) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> dis(0, 999999);
    std::stringstream ss;
    ss << prefix << "_" << std::chrono::system_clock::now().time_since_epoch().count() << "_" << dis(gen);
    if (!extension.empty()) {
        if (extension[0] != '.') ss << ".";
        ss << extension;
    }
    return ss.str();
}

bool ResourceManager::loadTexture(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_textures.find(name) != m_textures.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    std::vector<char> cachedData;
    if (loadFromCache(name, filePath, cachedData)) {
        sf::Texture texture;
        if (texture.loadFromMemory(cachedData.data(), cachedData.size())) {
            m_textures[name] = std::move(texture);
            updateResourceInfo(name, ResourceType::Texture, filePath, cachedData.size());
            if (options.persistent) m_infos[name].persistent = true;
            for (const auto& tag : options.tags) {
                m_tags[tag].push_back(name);
                m_infos[name].tags.push_back(tag);
            }
            if (!options.group.empty()) m_groups[options.group].push_back(name);
            invokeAndUnlock(lock, m_onLoad, name, ResourceType::Texture);
            return true;
        }
    }

    sf::Texture texture;
    if (!texture.loadFromFile(filePath)) {
        invokeAndUnlock(lock, m_onError, name, "Failed to load texture: " + filePath);
        return false;
    }

    if (m_cacheEnabled) {
        std::vector<char> rawFile = readFileBinary(filePath);
        saveToCache(name, filePath, rawFile);
    }

    m_textures[name] = std::move(texture);
    updateResourceInfo(name, ResourceType::Texture, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::Texture);
    return true;
}

bool ResourceManager::loadTextureFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_textures.find(name) != m_textures.end()) { updateAccessTime(name); return true; }

    sf::Texture texture;
    if (!texture.loadFromMemory(data, size)) {
        invokeAndUnlock(lock, m_onError, name, "Failed to load texture from memory");
        return false;
    }

    m_textures[name] = std::move(texture);
    updateResourceInfo(name, ResourceType::Texture, "memory", size);

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::Texture);
    return true;
}

bool ResourceManager::loadFont(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_fonts.find(name) != m_fonts.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    sf::Font font;
    if (!font.openFromFile(filePath)) { invokeAndUnlock(lock, m_onError, name, "Failed to load font: " + filePath); return false; }

    m_fonts[name] = std::move(font);
    updateResourceInfo(name, ResourceType::Font, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::Font);
    return true;
}

bool ResourceManager::loadFontFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_fonts.find(name) != m_fonts.end()) { updateAccessTime(name); return true; }

    sf::Font font;
    if (!font.openFromMemory(data, size)) { invokeAndUnlock(lock, m_onError, name, "Failed to load font from memory"); return false; }

    m_fonts[name] = std::move(font);
    updateResourceInfo(name, ResourceType::Font, "memory", size);

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::Font);
    return true;
}

bool ResourceManager::loadSoundBuffer(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_soundBuffers.find(name) != m_soundBuffers.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    sf::SoundBuffer buffer;
    if (!buffer.loadFromFile(filePath)) { invokeAndUnlock(lock, m_onError, name, "Failed to load sound: " + filePath); return false; }

    m_soundBuffers[name] = std::move(buffer);
    updateResourceInfo(name, ResourceType::SoundBuffer, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::SoundBuffer);
    return true;
}

bool ResourceManager::loadSoundFromMemory(const std::string& name, const void* data, size_t size, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_soundBuffers.find(name) != m_soundBuffers.end()) { updateAccessTime(name); return true; }

    sf::SoundBuffer buffer;
    if (!buffer.loadFromMemory(data, size)) { invokeAndUnlock(lock, m_onError, name, "Failed to load sound from memory"); return false; }

    m_soundBuffers[name] = std::move(buffer);
    updateResourceInfo(name, ResourceType::SoundBuffer, "memory", size);

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::SoundBuffer);
    return true;
}

bool ResourceManager::loadMusic(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_musics.find(name) != m_musics.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    sf::Music music;
    if (!music.openFromFile(filePath)) { invokeAndUnlock(lock, m_onError, name, "Failed to load music: " + filePath); return false; }

    m_musics[name] = std::move(music);
    updateResourceInfo(name, ResourceType::Music, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::Music);
    return true;
}

bool ResourceManager::loadImage(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_images.find(name) != m_images.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    sf::Image image;
    if (!image.loadFromFile(filePath)) { invokeAndUnlock(lock, m_onError, name, "Failed to load image: " + filePath); return false; }

    m_images[name] = std::move(image);
    updateResourceInfo(name, ResourceType::Image, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::Image);
    return true;
}

bool ResourceManager::loadShader(const std::string& name, const std::string& vertPath, const std::string& fragPath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_shaders.find(name) != m_shaders.end()) { updateAccessTime(name); return true; }

    sf::Shader shader;
    if (!shader.loadFromFile(vertPath, fragPath)) { invokeAndUnlock(lock, m_onError, name, "Failed to load shader: " + vertPath + ", " + fragPath); return false; }

    m_shaders[name] = std::move(shader);
    updateResourceInfo(name, ResourceType::Shader, vertPath + ";" + fragPath, 0);

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::Shader);
    return true;
}

bool ResourceManager::loadShaderVert(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_shaderVerts.find(name) != m_shaderVerts.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    sf::Shader shader;
    if (!shader.loadFromFile(filePath, sf::Shader::Type::Vertex)) { invokeAndUnlock(lock, m_onError, name, "Failed to load vertex shader: " + filePath); return false; }

    m_shaderVerts[name] = std::move(shader);
    updateResourceInfo(name, ResourceType::ShaderVert, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::ShaderVert);
    return true;
}

bool ResourceManager::loadShaderFrag(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_shaderFrags.find(name) != m_shaderFrags.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    sf::Shader shader;
    if (!shader.loadFromFile(filePath, sf::Shader::Type::Fragment)) { invokeAndUnlock(lock, m_onError, name, "Failed to load fragment shader: " + filePath); return false; }

    m_shaderFrags[name] = std::move(shader);
    updateResourceInfo(name, ResourceType::ShaderFrag, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::ShaderFrag);
    return true;
}

bool ResourceManager::loadINI(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_iniFiles.find(name) != m_iniFiles.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    auto ini = std::make_unique<CSimpleIniA>();
    ini->SetUnicode();
    if (ini->LoadFile(filePath.c_str()) < 0) { invokeAndUnlock(lock, m_onError, name, "Failed to load INI: " + filePath); return false; }

    m_iniFiles[name] = std::move(ini);
    updateResourceInfo(name, ResourceType::INI, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::INI);
    return true;
}

bool ResourceManager::loadJSON(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_jsonFiles.find(name) != m_jsonFiles.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    std::ifstream file(filePath);
    if (!file.is_open()) { invokeAndUnlock(lock, m_onError, name, "Failed to open JSON: " + filePath); return false; }

    nlohmann::json j;
    try { file >> j; } catch (const std::exception& e) { invokeAndUnlock(lock, m_onError, name, "Failed to parse JSON: " + std::string(e.what())); return false; }

    m_jsonFiles[name] = std::move(j);
    updateResourceInfo(name, ResourceType::JSON, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::JSON);
    return true;
}

bool ResourceManager::loadMap(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);
    if (m_maps.find(name) != m_maps.end()) { updateAccessTime(name); return true; }
    if (!fileExists(filePath)) { invokeAndUnlock(lock, m_onError, name, "File not found: " + filePath); return false; }

    MapData data;
    if (!data.map.load(filePath)) { invokeAndUnlock(lock, m_onError, name, "Failed to load map: " + filePath); return false; }

    const auto& tilesets = data.map.getTilesets();
    data.tilesets.resize(tilesets.size());

    std::string basePath = fs::path(filePath).parent_path().string();
    for (size_t i = 0; i < tilesets.size(); i++) {
        std::string imagePath = basePath + "/" + tilesets[i].getImagePath();
        if (!data.tilesets[i].loadFromFile(imagePath)) {
            invokeAndUnlock(lock, m_onError, name, "Failed to load tileset: " + imagePath);
            return false;
        }
    }

    sf::Vector2u mapSize;
    mapSize.x = data.map.getTileCount().x;
    mapSize.y = data.map.getTileCount().y;

    sf::Vector2u tileSize;
    tileSize.x = data.map.getTileSize().x;
    tileSize.y = data.map.getTileSize().y;

    for (const auto& layer : data.map.getLayers()) {
        if (layer->getType() != tmx::Layer::Type::Tile) continue;
        const tmx::TileLayer* tileLayer = dynamic_cast<const tmx::TileLayer*>(layer.get());
        if (!tileLayer) continue;

        sf::VertexArray vertices(sf::PrimitiveType::Triangles);
        const auto& tiles = tileLayer->getTiles();

        for (size_t y = 0; y < mapSize.y; y++) {
            for (size_t x = 0; x < mapSize.x; x++) {
                size_t idx = y * mapSize.x + x;
                if (idx >= tiles.size()) continue;

                uint32_t gid = tiles[idx].ID;
                if (gid == 0) continue;

                int tilesetIdx = -1;
                int localId = 0;
                for (size_t ts = 0; ts < tilesets.size(); ts++) {
                    if (gid >= tilesets[ts].getFirstGID() && gid < tilesets[ts].getFirstGID() + tilesets[ts].getTileCount()) {
                        tilesetIdx = (int)ts; localId = gid - tilesets[ts].getFirstGID(); break;
                    }
                }
                if (tilesetIdx < 0) continue;

                int columns = tilesets[tilesetIdx].getColumnCount();
                int tu = localId % columns;
                int tv = localId / columns;

                float px = (float)(x * tileSize.x); float py = (float)(y * tileSize.y);
                float tx = (float)(tu * tileSize.x); float ty = (float)(tv * tileSize.y);

                sf::Vertex v0, v1, v2, v3;
                v0.position = {px, py};
                v1.position = {px + (float)tileSize.x, py};
                v2.position = {px + (float)tileSize.x, py + (float)tileSize.y};
                v3.position = {px, py + (float)tileSize.y};

                v0.texCoords = {tx, ty};
                v1.texCoords = {tx + (float)tileSize.x, ty};
                v2.texCoords = {tx + (float)tileSize.x, ty + (float)tileSize.y};
                v3.texCoords = {tx, ty + (float)tileSize.y};

                vertices.append(v0); vertices.append(v1); vertices.append(v2);
                vertices.append(v0); vertices.append(v2); vertices.append(v3);
            }
        }
        data.layers.push_back(std::move(vertices));
    }

    m_maps[name] = std::move(data);
    updateResourceInfo(name, ResourceType::Map, filePath, fs::file_size(filePath));

    if (options.persistent) m_infos[name].persistent = true;
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    if (!options.group.empty()) m_groups[options.group].push_back(name);

    invokeAndUnlock(lock, m_onLoad, name, ResourceType::Map);
    return true;
}

bool ResourceManager::loadTGUIFont(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);

    if (m_tguiFonts.find(name) != m_tguiFonts.end()) {
        updateAccessTime(name);
        return true;
    }

    tgui::Font font;
    try {
        font = tgui::Font(filePath);
        if (font == nullptr) {
            auto onError = m_onError;
            auto onOptionError = options.onError;
            lock.unlock();
            if (onError) onError(name, "Failed to load TGUI Font: " + filePath);
            if (onOptionError) onOptionError(filePath);
            return false;
        }
    } catch (const tgui::Exception& e) {
        const std::string error = std::string("TGUI Font exception: ") + e.what();
        auto onError = m_onError;
        auto onOptionError = options.onError;
        lock.unlock();
        if (onError) onError(name, error);
        if (onOptionError) onOptionError(filePath);
        return false;
    }

    m_tguiFonts[name] = font;
    size_t fileSize = fs::exists(filePath) ? fs::file_size(filePath) : 0;
    updateResourceInfo(name, ResourceType::TGUIFont, filePath, fileSize);

    if (options.persistent) m_infos[name].persistent = true;
    if (!options.group.empty()) m_groups[options.group].push_back(name);
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }

    auto onComplete = options.onComplete;
    invokeAndUnlock(lock, m_onLoad, name, ResourceType::TGUIFont);
    if (onComplete) onComplete();
    return true;
}

bool ResourceManager::loadTGUITexture(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    std::unique_lock lock(m_mutex);

    if (m_tguiTextures.find(name) != m_tguiTextures.end()) {
        updateAccessTime(name);
        return true;
    }

    tgui::Texture texture;
    try {
        texture.load(filePath);
    } catch (const tgui::Exception& e) {
        const std::string error = std::string("TGUI Texture load exception: ") + e.what();
        auto onError = m_onError;
        auto onOptionError = options.onError;
        lock.unlock();
        if (onError) onError(name, error);
        if (onOptionError) onOptionError(filePath);
        return false;
    }

    m_tguiTextures[name] = texture;
    size_t fileSize = fs::exists(filePath) ? fs::file_size(filePath) : 0;
    updateResourceInfo(name, ResourceType::TGUITexture, filePath, fileSize);

    if (options.persistent) m_infos[name].persistent = true;
    if (!options.group.empty()) m_groups[options.group].push_back(name);
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }

    auto onComplete = options.onComplete;
    invokeAndUnlock(lock, m_onLoad, name, ResourceType::TGUITexture);
    if (onComplete) onComplete();
    return true;
}

bool ResourceManager::loadAudioEngineSound(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    if (!m_audioManager || !m_audioManager->loadSound(name, filePath)) {
        const std::string error = "Failed to load audio engine sound: " + filePath;
        if (m_onError) m_onError(name, error);
        if (options.onError) options.onError(error);
        return false;
    }
    std::unique_lock lock(m_mutex);
    updateResourceInfo(name, ResourceType::AudioEngineSound, filePath, fs::exists(filePath) ? fs::file_size(filePath) : 0);
    if (options.persistent) m_infos[name].persistent = true;
    if (!options.group.empty()) m_groups[options.group].push_back(name);
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    auto onComplete = options.onComplete;
    invokeAndUnlock(lock, m_onLoad, name, ResourceType::AudioEngineSound);
    if (onComplete) onComplete();
    return true;
}

bool ResourceManager::loadAudioEngineMusic(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    if (!m_audioManager || !m_audioManager->loadMusic(name, filePath)) {
        const std::string error = "Failed to load audio engine music: " + filePath;
        if (m_onError) m_onError(name, error);
        if (options.onError) options.onError(error);
        return false;
    }
    std::unique_lock lock(m_mutex);
    updateResourceInfo(name, ResourceType::AudioEngineMusic, filePath, fs::exists(filePath) ? fs::file_size(filePath) : 0);
    if (options.persistent) m_infos[name].persistent = true;
    if (!options.group.empty()) m_groups[options.group].push_back(name);
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    auto onComplete = options.onComplete;
    invokeAndUnlock(lock, m_onLoad, name, ResourceType::AudioEngineMusic);
    if (onComplete) onComplete();
    return true;
}

void ResourceManager::setVideoManager(Video::VideoManager* vm) {
    m_videoManager = vm;
    m_videoAlive = vm ? vm->lifetimeToken() : std::weak_ptr<int>();
}

bool ResourceManager::loadVideo(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    Video::VideoManager* videos = videoManager();
    if (!videos || !videos->load(name, filePath)) {
        const std::string error = !videos ? "No VideoManager set for video: " + filePath
                                          : "Failed to load video: " + videos->lastError();
        if (m_onError) m_onError(name, error);
        if (options.onError) options.onError(error);
        return false;
    }
    std::unique_lock lock(m_mutex);
    updateResourceInfo(name, ResourceType::Video, filePath, fs::exists(filePath) ? fs::file_size(filePath) : 0);
    if (options.persistent) m_infos[name].persistent = true;
    if (!options.group.empty()) m_groups[options.group].push_back(name);
    for (const auto& tag : options.tags) {
        m_tags[tag].push_back(name);
        m_infos[name].tags.push_back(tag);
    }
    auto onLoad = m_onLoad;
    lock.unlock();
    if (onLoad) onLoad(name, ResourceType::Video);
    if (options.onComplete) options.onComplete();
    return true;
}

bool ResourceManager::hasVideo(const std::string& name) const {
    std::shared_lock lock(m_mutex);
    auto it = m_infos.find(resolveAliasUnlocked(name));
    return it != m_infos.end() && it->second.type == ResourceType::Video;
}

bool ResourceManager::loadBatch(const std::vector<BatchItem>& items, ProgressCallback onProgress) {
    int total = (int)items.size();
    int loaded = 0;
    bool allSuccess = true;

    for (const auto& item : items) {
        bool success = false;
        switch (item.type) {
            case ResourceType::Texture: success = loadTexture(item.name, item.path, item.options); break;
            case ResourceType::Font: success = loadFont(item.name, item.path, item.options); break;
            case ResourceType::SoundBuffer: success = loadSoundBuffer(item.name, item.path, item.options); break;
            case ResourceType::Music: success = loadMusic(item.name, item.path, item.options); break;
            case ResourceType::Image: success = loadImage(item.name, item.path, item.options); break;
            case ResourceType::Shader: success = loadShader(item.name, item.path, item.path, item.options); break;
            case ResourceType::INI: success = loadINI(item.name, item.path, item.options); break;
            case ResourceType::JSON: success = loadJSON(item.name, item.path, item.options); break;
            case ResourceType::Map: success = loadMap(item.name, item.path, item.options); break;
            case ResourceType::AudioEngineSound: success = loadAudioEngineSound(item.name, item.path, item.options); break;
            case ResourceType::AudioEngineMusic: success = loadAudioEngineMusic(item.name, item.path, item.options); break;
            case ResourceType::Video: success = loadVideo(item.name, item.path, item.options); break;
            case ResourceType::TGUIFont: success = loadTGUIFont(item.name, item.path, item.options); break;
            case ResourceType::TGUITexture: success = loadTGUITexture(item.name, item.path, item.options); break;
            default: break;
        }

        if (!success) allSuccess = false;
        loaded++;

        if (onProgress) onProgress(loaded, total, item.name);
    }
    return allSuccess;
}

bool ResourceManager::loadDirectory(const std::string& directory, ResourceType type, const LoadOptions& options) {
    if (!fs::exists(directory) || !fs::is_directory(directory)) return false;
    std::vector<BatchItem> items;

    for (const auto& entry : fs::directory_iterator(directory)) {
        if (!entry.is_regular_file()) continue;

        std::string path = entry.path().string();
        std::string name = entry.path().stem().string();
        std::string ext = entry.path().extension().string();

        switch (type) {
            case ResourceType::Texture:
            case ResourceType::TGUITexture:
                if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga") items.push_back({name, path, type, options});
                break;
            case ResourceType::Font:
            case ResourceType::TGUIFont:
                if (ext == ".ttf" || ext == ".otf") items.push_back({name, path, type, options});
                break;
            case ResourceType::SoundBuffer:
            case ResourceType::AudioEngineSound:
            case ResourceType::AudioEngineMusic:
                if (ext == ".wav" || ext == ".ogg" || ext == ".flac" || ext == ".mp3") items.push_back({name, path, type, options});
                break;
            case ResourceType::Video:
                if (ext == ".mp4" || ext == ".mkv" || ext == ".webm" || ext == ".mov" || ext == ".avi" ||
                    ext == ".mpg" || ext == ".mpeg" || ext == ".ogv") items.push_back({name, path, type, options});
                break;
            case ResourceType::JSON:
                if (ext == ".json") items.push_back({name, path, type, options});
                break;
            case ResourceType::Map:
                if (ext == ".tmx") items.push_back({name, path, type, options});
                break;
            case ResourceType::INI:
                if (ext == ".ini") items.push_back({name, path, type, options});
                break;
            default: break;
        }
    }
    return loadBatch(items);
}

bool ResourceManager::loadFromManifest(const std::string& manifestPath) {
    nlohmann::json manifest;
    std::ifstream file(manifestPath);
    if (!file.is_open()) return false;
    try { file >> manifest; } catch (...) { return false; }

    std::vector<BatchItem> items;
    auto parseSection = [&](const std::string& section, ResourceType type) {
        if (manifest.contains(section)) {
            for (const auto& item : manifest[section]) {
                std::string name = item.value("name", "");
                std::string path = item.value("path", "");
                if (!name.empty() && !path.empty()) items.push_back({name, path, type, {}});
            }
        }
    };

    parseSection("textures", ResourceType::Texture);
    parseSection("fonts", ResourceType::Font);
    parseSection("sounds", ResourceType::SoundBuffer);
    parseSection("maps", ResourceType::Map);
    parseSection("audio_engine_sounds", ResourceType::AudioEngineSound);
    parseSection("audio_engine_music", ResourceType::AudioEngineMusic);
    parseSection("videos", ResourceType::Video);
    parseSection("tgui_fonts", ResourceType::TGUIFont);
    parseSection("tgui_textures", ResourceType::TGUITexture);

    return loadBatch(items);
}

void ResourceManager::asyncWorker() {
    while (true) {
        AsyncTask task;
        {
            std::unique_lock lock(m_asyncMutex);
            m_asyncCV.wait(lock, [this] { return !m_asyncRunning || !m_asyncQueue.empty(); });
            if (!m_asyncRunning && m_asyncQueue.empty()) break;
            if (m_asyncQueue.empty()) continue;
            task = std::move(m_asyncQueue.front());
            m_asyncQueue.pop();
            ++m_asyncActiveCount;
        }

        bool loaded = false;
        try {
            task.loader();
            loaded = true;
        } catch (const std::exception& exception) {
            std::cerr << "[ResourceManager] Async load failed: " << exception.what() << std::endl;
        } catch (...) {
            std::cerr << "[ResourceManager] Async load failed with an unknown exception" << std::endl;
        }

        if (loaded && task.options.onComplete) {
            try {
                task.options.onComplete();
            } catch (const std::exception& exception) {
                std::cerr << "[ResourceManager] Async completion callback failed: "
                          << exception.what() << std::endl;
            } catch (...) {
                std::cerr << "[ResourceManager] Async completion callback failed with an unknown exception"
                          << std::endl;
            }
        }

        {
            std::lock_guard lock(m_asyncMutex);
            --m_asyncActiveCount;
        }
        m_asyncCV.notify_all();
    }
}

std::future<bool> ResourceManager::loadTextureAsync(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    auto promise = std::make_shared<std::promise<bool>>();
    std::future<bool> future = promise->get_future();
    AsyncTask task{name, filePath, ResourceType::Texture, options, [this, name, filePath, options, promise]() { promise->set_value(loadTexture(name, filePath, options)); }};
    { std::lock_guard lock(m_asyncMutex); m_asyncQueue.push(std::move(task)); m_asyncCV.notify_one(); }
    return future;
}

std::future<bool> ResourceManager::loadFontAsync(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    auto promise = std::make_shared<std::promise<bool>>();
    std::future<bool> future = promise->get_future();
    AsyncTask task{name, filePath, ResourceType::Font, options, [this, name, filePath, options, promise]() { promise->set_value(loadFont(name, filePath, options)); }};
    { std::lock_guard lock(m_asyncMutex); m_asyncQueue.push(std::move(task)); m_asyncCV.notify_one(); }
    return future;
}

std::future<bool> ResourceManager::loadSoundAsync(const std::string& name, const std::string& filePath, const LoadOptions& options) {
    auto promise = std::make_shared<std::promise<bool>>();
    std::future<bool> future = promise->get_future();
    AsyncTask task{name, filePath, ResourceType::SoundBuffer, options, [this, name, filePath, options, promise]() { promise->set_value(loadSoundBuffer(name, filePath, options)); }};
    { std::lock_guard lock(m_asyncMutex); m_asyncQueue.push(std::move(task)); m_asyncCV.notify_one(); }
    return future;
}

void ResourceManager::waitForAsync() {
    std::unique_lock lock(m_asyncMutex);
    m_asyncCV.wait(lock, [this] {
        return m_asyncQueue.empty() && m_asyncActiveCount == 0;
    });
}

void ResourceManager::cancelAsync() {
    {
        std::lock_guard lock(m_asyncMutex);
        std::queue<AsyncTask> empty;
        std::swap(m_asyncQueue, empty);
    }
    m_asyncCV.notify_all();
}

void ResourceManager::setAlias(const std::string& alias, const std::string& realName) {
    std::unique_lock lock(m_mutex); m_alias[alias] = realName;
}

void ResourceManager::removeAlias(const std::string& alias) {
    std::unique_lock lock(m_mutex); m_alias.erase(alias);
}

bool ResourceManager::loadWithAlias(const std::string& alias, const std::string& filePath, ResourceType type) {
    std::string name = alias;
    switch (type) {
        case ResourceType::Texture: return loadTexture(name, filePath);
        case ResourceType::Font: return loadFont(name, filePath);
        case ResourceType::SoundBuffer: return loadSoundBuffer(name, filePath);
        case ResourceType::Music: return loadMusic(name, filePath);
        case ResourceType::Image: return loadImage(name, filePath);
        case ResourceType::TGUIFont: return loadTGUIFont(name, filePath);
        case ResourceType::TGUITexture: return loadTGUITexture(name, filePath);
        default: return false;
    }
}

sf::Texture& ResourceManager::getTexture(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_textures.at(realName); }
sf::Font& ResourceManager::getFont(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_fonts.at(realName); }
sf::SoundBuffer& ResourceManager::getSoundBuffer(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_soundBuffers.at(realName); }
sf::Music& ResourceManager::getMusic(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_musics.at(realName); }
sf::Image& ResourceManager::getImage(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_images.at(realName); }
sf::Shader& ResourceManager::getShader(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_shaders.at(realName); }
sf::Shader& ResourceManager::getShaderVert(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_shaderVerts.at(realName); }
sf::Shader& ResourceManager::getShaderFrag(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_shaderFrags.at(realName); }
CSimpleIniA* ResourceManager::getINI(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); auto it = m_iniFiles.find(realName); return it != m_iniFiles.end() ? it->second.get() : nullptr; }
nlohmann::json& ResourceManager::getJSON(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_jsonFiles.at(realName); }
tgui::Font& ResourceManager::getTGUIFont(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_tguiFonts.at(realName); }
tgui::Texture& ResourceManager::getTGUITexture(const std::string& name) { std::unique_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); updateAccessTime(realName); return m_tguiTextures.at(realName); }

bool ResourceManager::hasTexture(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_textures.find(realName) != m_textures.end(); }
bool ResourceManager::hasFont(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_fonts.find(realName) != m_fonts.end(); }
bool ResourceManager::hasSoundBuffer(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_soundBuffers.find(realName) != m_soundBuffers.end(); }
bool ResourceManager::hasMusic(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_musics.find(realName) != m_musics.end(); }
bool ResourceManager::hasImage(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_images.find(realName) != m_images.end(); }
bool ResourceManager::hasShader(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_shaders.find(realName) != m_shaders.end() || m_shaderVerts.find(realName) != m_shaderVerts.end() || m_shaderFrags.find(realName) != m_shaderFrags.end(); }
bool ResourceManager::hasINI(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_iniFiles.find(realName) != m_iniFiles.end(); }
bool ResourceManager::hasJSON(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_jsonFiles.find(realName) != m_jsonFiles.end(); }
bool ResourceManager::hasMap(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_maps.find(realName) != m_maps.end(); }
bool ResourceManager::hasTGUIFont(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_tguiFonts.find(realName) != m_tguiFonts.end(); }
bool ResourceManager::hasTGUITexture(const std::string& name) const { std::shared_lock lock(m_mutex); std::string realName = resolveAliasUnlocked(name); return m_tguiTextures.find(realName) != m_tguiTextures.end(); }
bool ResourceManager::has(const std::string& name) const { return hasTexture(name) || hasFont(name) || hasSoundBuffer(name) || hasMusic(name) || hasImage(name) || hasShader(name) || hasINI(name) || hasJSON(name) || hasMap(name) || hasTGUIFont(name) || hasTGUITexture(name) || hasVideo(name); }
bool ResourceManager::hasAlias(const std::string& alias) const { std::shared_lock lock(m_mutex); return m_alias.find(alias) != m_alias.end(); }

void ResourceManager::unload(const std::string& name) {
    std::unique_lock lock(m_mutex);
    std::string realName = resolveAliasUnlocked(name);

    auto it = m_infos.find(realName);
    auto onUnload = m_onUnload;
    const bool notifyUnload = onUnload && it != m_infos.end();
    const ResourceType unloadedType = notifyUnload ? it->second.type : ResourceType::Custom;
    const bool isVideo = it != m_infos.end() && it->second.type == ResourceType::Video;

    m_textures.erase(realName); m_fonts.erase(realName); m_soundBuffers.erase(realName);
    m_musics.erase(realName); m_images.erase(realName); m_shaders.erase(realName);
    m_shaderVerts.erase(realName); m_shaderFrags.erase(realName); m_iniFiles.erase(realName);
    m_jsonFiles.erase(realName); m_maps.erase(realName); m_customResources.erase(realName);
    m_tguiFonts.erase(realName); m_tguiTextures.erase(realName);

    for (auto& [tag, vec] : m_tags) {
        vec.erase(std::remove(vec.begin(), vec.end(), realName), vec.end());
    }
    for (auto& [group, vec] : m_groups) {
        vec.erase(std::remove(vec.begin(), vec.end(), realName), vec.end());
    }

    if (it != m_infos.end()) {
        m_stats.totalMemoryBytes = (m_stats.totalMemoryBytes >= it->second.sizeBytes)
            ? (m_stats.totalMemoryBytes - it->second.sizeBytes)
            : 0;
        m_infos.erase(it);
    }
    lock.unlock();
    // hors verrou : decharger une cinematique en cours appelle les callbacks du jeu
    if (isVideo) if (auto* videos = videoManager()) videos->unload(realName);
    if (notifyUnload) onUnload(realName, unloadedType);
}

void ResourceManager::unloadByType(ResourceType type) {
    std::vector<std::string> toUnload;
    {
        std::shared_lock lock(m_mutex);
        for (const auto& [name, info] : m_infos) {
            if (info.type == type) toUnload.push_back(name);
        }
    }
    for (const auto& name : toUnload) unload(name);
}

void ResourceManager::unloadByTag(const std::string& tag) {
    auto resources = getByTag(tag);
    for (const auto& name : resources) unload(name);
}

void ResourceManager::unloadByGroup(const std::string& group) {
    auto resources = getGroup(group);
    for (const auto& name : resources) unload(name);
}

void ResourceManager::unloadUnused() {
    std::vector<std::string> toUnload;
    {
        std::shared_lock lock(m_mutex);
        for (const auto& [name, info] : m_infos) {
            if (!info.persistent && info.refCount == 0) toUnload.push_back(name);
        }
    }
    for (const auto& name : toUnload) unload(name);
}

void ResourceManager::unloadAll() {
    std::unique_lock lock(m_mutex);
    std::vector<std::string> videoNames;
    for (const auto& [name, info] : m_infos)
        if (info.type == ResourceType::Video) videoNames.push_back(name);
    m_textures.clear(); m_fonts.clear(); m_soundBuffers.clear(); m_musics.clear();
    m_images.clear(); m_shaders.clear(); m_shaderVerts.clear(); m_shaderFrags.clear();
    m_iniFiles.clear(); m_jsonFiles.clear(); m_maps.clear(); m_customResources.clear();
    m_tguiFonts.clear(); m_tguiTextures.clear();
    m_infos.clear(); m_groups.clear(); m_tags.clear(); m_alias.clear();
    m_stats.totalMemoryBytes = 0;
    lock.unlock();
    if (auto* videos = videoManager())
        for (const auto& name : videoNames) videos->unload(name);
}

void ResourceManager::clearCache() {
    if (!fs::exists(m_cacheDirectory)) return;
    for (const auto& entry : fs::directory_iterator(m_cacheDirectory)) {
        if (entry.path().extension() == ".cache") fs::remove(entry.path());
    }
}

void ResourceManager::addToGroup(const std::string& group, const std::string& resource) {
    std::unique_lock lock(m_mutex);
    m_groups[group].push_back(resource);
}

void ResourceManager::removeFromGroup(const std::string& group, const std::string& resource) {
    std::unique_lock lock(m_mutex);
    auto it = m_groups.find(group);
    if (it != m_groups.end()) { auto& vec = it->second; vec.erase(std::remove(vec.begin(), vec.end(), resource), vec.end()); }
}

std::vector<std::string> ResourceManager::getGroup(const std::string& group) const {
    std::shared_lock lock(m_mutex);
    auto it = m_groups.find(group);
    return it != m_groups.end() ? it->second : std::vector<std::string>();
}

void ResourceManager::addTag(const std::string& resource, const std::string& tag) {
    std::unique_lock lock(m_mutex);
    m_tags[tag].push_back(resource);
    auto it = m_infos.find(resource);
    if (it != m_infos.end()) it->second.tags.push_back(tag);
}

void ResourceManager::removeTag(const std::string& resource, const std::string& tag) {
    std::unique_lock lock(m_mutex);
    auto it = m_tags.find(tag);
    if (it != m_tags.end()) { auto& vec = it->second; vec.erase(std::remove(vec.begin(), vec.end(), resource), vec.end()); }
    auto it2 = m_infos.find(resource);
    if (it2 != m_infos.end()) { auto& tags = it2->second.tags; tags.erase(std::remove(tags.begin(), tags.end(), tag), tags.end()); }
}

std::vector<std::string> ResourceManager::getByTag(const std::string& tag) const {
    std::shared_lock lock(m_mutex);
    auto it = m_tags.find(tag);
    return it != m_tags.end() ? it->second : std::vector<std::string>();
}

void ResourceManager::setPersistent(const std::string& name, bool persistent) {
    std::unique_lock lock(m_mutex);
    auto it = m_infos.find(name);
    if (it != m_infos.end()) it->second.persistent = persistent;
}

bool ResourceManager::isPersistent(const std::string& name) const {
    std::shared_lock lock(m_mutex);
    auto it = m_infos.find(name);
    return it != m_infos.end() && it->second.persistent;
}

void ResourceManager::makeAllPersistent() {
    std::unique_lock lock(m_mutex);
    for (auto& [name, info] : m_infos) info.persistent = true;
}

void ResourceManager::makeNonePersistent() {
    std::unique_lock lock(m_mutex);
    for (auto& [name, info] : m_infos) info.persistent = false;
}

ResourceInfo ResourceManager::getInfo(const std::string& name) const {
    std::shared_lock lock(m_mutex);
    std::string realName = resolveAliasUnlocked(name);
    auto it = m_infos.find(realName);
    return it != m_infos.end() ? it->second : ResourceInfo();
}

std::vector<std::string> ResourceManager::getAllNames() const { std::shared_lock lock(m_mutex); std::vector<std::string> names; for (const auto& [name, _] : m_infos) names.push_back(name); return names; }
std::vector<ResourceInfo> ResourceManager::getAllInfos() const { std::shared_lock lock(m_mutex); std::vector<ResourceInfo> infos; for (const auto& [_, info] : m_infos) infos.push_back(info); return infos; }
size_t ResourceManager::getMemoryUsage() const { std::shared_lock lock(m_mutex); return m_stats.totalMemoryBytes; }
size_t ResourceManager::getResourceCount() const { std::shared_lock lock(m_mutex); return m_infos.size(); }
size_t ResourceManager::getResourceCount(ResourceType type) const { std::shared_lock lock(m_mutex); size_t count = 0; for (const auto& [_, info] : m_infos) if (info.type == type) count++; return count; }

void ResourceManager::renderMap(const std::string& name, sf::RenderWindow& window) {
    std::shared_lock lock(m_mutex);
    auto it = m_maps.find(name);
    if (it == m_maps.end()) return;
    MapData& data = it->second;
    sf::RenderStates states;
    states.transform.translate(data.position);
    states.transform.scale(data.scale);
    for (const auto& layer : data.layers) {
        if (!data.tilesets.empty()) states.texture = &data.tilesets[0];
        window.draw(layer, states);
    }
}

void ResourceManager::setMapPosition(const std::string& name, float x, float y) {
    std::unique_lock lock(m_mutex);
    auto it = m_maps.find(name);
    if (it != m_maps.end()) it->second.position = {x, y};
}

void ResourceManager::setMapScale(const std::string& name, float x, float y) {
    std::unique_lock lock(m_mutex);
    auto it = m_maps.find(name);
    if (it != m_maps.end()) it->second.scale = {x, y};
}

void ResourceManager::printStats() const {
    std::shared_lock lock(m_mutex);
    auto now = std::chrono::steady_clock::now();
    auto uptime = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_stats.startTime).count() / 1000.0;
    std::cout << "\n=== RESSOURCE MANAGER STATS ===\n";
    std::cout << "Uptime: " << uptime << "s\n";
    std::cout << "Total Memory: " << m_stats.totalMemoryBytes / (1024.0 * 1024.0) << " MB\n";
    std::cout << "Total Loads: " << m_stats.totalLoads << "\n";
    std::cout << "Cache Hits: " << m_stats.cacheHits << "\n";
    std::cout << "Cache Misses: " << m_stats.cacheMisses << "\n";
    std::cout << "Resources by type:\n";
    std::cout << "  - Textures: " << m_textures.size() << "\n";
    std::cout << "  - Fonts: " << m_fonts.size() << "\n";
    std::cout << "  - Sounds: " << m_soundBuffers.size() << "\n";
    std::cout << "  - Musics: " << m_musics.size() << "\n";
    std::cout << "  - Images: " << m_images.size() << "\n";
    std::cout << "  - Shaders: " << m_shaders.size() << "\n";
    std::cout << "  - INI: " << m_iniFiles.size() << "\n";
    std::cout << "  - JSON: " << m_jsonFiles.size() << "\n";
    std::cout << "  - Maps: " << m_maps.size() << "\n";
    std::cout << "  - TGUI Fonts: " << m_tguiFonts.size() << "\n";
    std::cout << "  - TGUI Textures: " << m_tguiTextures.size() << "\n";
    std::cout << "==============================\n";
}

void ResourceManager::printResources() const {
    std::shared_lock lock(m_mutex);
    std::cout << "\n=== LOADED RESOURCES ===\n";
    for (const auto& [name, info] : m_infos) {
        std::string typeStr = "Unknown";
        if (info.type == ResourceType::Texture) typeStr = "Texture";
        else if (info.type == ResourceType::Font) typeStr = "Font";
        else if (info.type == ResourceType::SoundBuffer) typeStr = "Sound";
        else if (info.type == ResourceType::Music) typeStr = "Music";
        else if (info.type == ResourceType::Image) typeStr = "Image";
        else if (info.type == ResourceType::JSON) typeStr = "JSON";
        else if (info.type == ResourceType::Map) typeStr = "Map";
        else if (info.type == ResourceType::Video) typeStr = "Video";
        else if (info.type == ResourceType::TGUIFont) typeStr = "TGUIFont";
        else if (info.type == ResourceType::TGUITexture) typeStr = "TGUITexture";
        std::cout << "  " << name << " (" << typeStr << ") - " << info.sizeBytes / 1024 << " KB - persistent: " << (info.persistent ? "yes" : "no") << "\n";
    }
    std::cout << "=========================\n";
}

void ResourceManager::dumpToFile(const std::string& filePath) const {
    std::shared_lock lock(m_mutex);
    nlohmann::json dump;
    dump["stats"] = { {"totalMemoryBytes", m_stats.totalMemoryBytes}, {"totalLoads", m_stats.totalLoads}, {"cacheHits", m_stats.cacheHits}, {"cacheMisses", m_stats.cacheMisses} };
    for (const auto& [name, info] : m_infos) {
        dump["resources"][name] = { {"type", (int)info.type}, {"path", info.filePath}, {"sizeBytes", info.sizeBytes}, {"persistent", info.persistent}, {"tags", info.tags} };
    }
    std::ofstream file(filePath);
    if (file.is_open()) file << dump.dump(4);
}

bool ResourceManager::loadFromDump(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) return false;
    nlohmann::json dump;
    try { file >> dump; } catch (...) { return false; }
    if (dump.contains("resources")) {
        for (const auto& [name, info] : dump["resources"].items()) {
            std::string path = info.value("path", "");
            ResourceType type = (ResourceType)info.value("type", 0);
            LoadOptions opts; opts.persistent = info.value("persistent", false);
            switch (type) {
                case ResourceType::Texture: if (fs::exists(path)) loadTexture(name, path, opts); break;
                case ResourceType::Font: if (fs::exists(path)) loadFont(name, path, opts); break;
                case ResourceType::SoundBuffer: if (fs::exists(path)) loadSoundBuffer(name, path, opts); break;
                case ResourceType::JSON: if (fs::exists(path)) loadJSON(name, path, opts); break;
                case ResourceType::Map: if (fs::exists(path)) loadMap(name, path, opts); break;
                case ResourceType::TGUIFont: if (fs::exists(path)) loadTGUIFont(name, path, opts); break;
                case ResourceType::TGUITexture: if (fs::exists(path)) loadTGUITexture(name, path, opts); break;
                default: break;
            }
        }
    }
    return true;
}

std::string ResourceManager::getResourcePath(const std::string& name) const {
    std::shared_lock lock(m_mutex);
    auto it = m_infos.find(name);
    return it != m_infos.end() ? it->second.filePath : "";
}

nlohmann::json ResourceManager::serializeState() const {
    std::shared_lock lock(m_mutex);
    nlohmann::json state;
    state["timestamp"] = std::chrono::system_clock::now().time_since_epoch().count();
    for (const auto& [name, info] : m_infos) {
        state["resources"][name] = { {"type", (int)info.type}, {"path", info.filePath}, {"persistent", info.persistent} };
    }
    return state;
}

bool ResourceManager::deserializeState(const nlohmann::json& state) {
    if (!state.contains("resources")) return false;
    for (const auto& [name, info] : state["resources"].items()) {
        std::string path = info.value("path", "");
        ResourceType type = (ResourceType)info.value("type", 0);
        LoadOptions opts; opts.persistent = info.value("persistent", false);
        switch (type) {
            case ResourceType::Texture: if (fs::exists(path)) loadTexture(name, path, opts); break;
            case ResourceType::Font: if (fs::exists(path)) loadFont(name, path, opts); break;
            case ResourceType::SoundBuffer: if (fs::exists(path)) loadSoundBuffer(name, path, opts); break;
            case ResourceType::TGUIFont: if (fs::exists(path)) loadTGUIFont(name, path, opts); break;
            case ResourceType::TGUITexture: if (fs::exists(path)) loadTGUITexture(name, path, opts); break;
            default: break;
        }
    }
    return true;
}

bool ResourceManager::saveState(const std::string& filePath) const {
    nlohmann::json state = serializeState();
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << state.dump(4);
    return true;
}

bool ResourceManager::loadState(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) return false;
    nlohmann::json state;
    try { file >> state; } catch (...) { return false; }
    return deserializeState(state);
}

bool ResourceManager::reload(const std::string& name) {
    std::string path;
    ResourceType type;
    bool persistent = false;
    {
        std::shared_lock lock(m_mutex);
        auto it = m_infos.find(name);
        if (it == m_infos.end()) return false;
        path = it->second.filePath;
        type = it->second.type;
        persistent = it->second.persistent;
    }

    unload(name);
    LoadOptions opts; opts.persistent = persistent;
    switch (type) {
        case ResourceType::Texture: return loadTexture(name, path, opts);
        case ResourceType::Font: return loadFont(name, path, opts);
        case ResourceType::SoundBuffer: return loadSoundBuffer(name, path, opts);
        case ResourceType::JSON: return loadJSON(name, path, opts);
        case ResourceType::Video: return loadVideo(name, path, opts);
        case ResourceType::Map: return loadMap(name, path, opts);
        case ResourceType::TGUIFont: return loadTGUIFont(name, path, opts);
        case ResourceType::TGUITexture: return loadTGUITexture(name, path, opts);
        default: return false;
    }
}

int ResourceManager::reloadAll() {
    int count = 0;
    std::vector<std::string> names = getAllNames();
    for (const auto& name : names) if (reload(name)) count++;
    return count;
}

int ResourceManager::reloadByType(ResourceType type) {
    std::vector<std::string> names;
    {
        std::shared_lock lock(m_mutex);
        for (const auto& [name, info] : m_infos) {
            if (info.type == type) names.push_back(name);
        }
    }
    int count = 0;
    for (const auto& name : names) {
        if (reload(name)) count++;
    }
    return count;
}

void ResourceManager::watchFile(const std::string& path, std::function<void()> callback) {
    (void)path; (void)callback;
}

void ResourceManager::updateFileWatcher(float dt) {
    (void)dt;
}

void ResourceManager::registerTexture(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::Texture, o); }
void ResourceManager::registerFont(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::Font, o); }
void ResourceManager::registerSound(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::SoundBuffer, o); }
void ResourceManager::registerMusic(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::Music, o); }
void ResourceManager::registerAudioEngineSound(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::AudioEngineSound, o); }
void ResourceManager::registerAudioEngineMusic(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::AudioEngineMusic, o); }
void ResourceManager::registerVideo(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::Video, o); }
void ResourceManager::registerMap(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::Map, o); }
void ResourceManager::registerJSON(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::JSON, o); }
void ResourceManager::registerTGUIFont(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::TGUIFont, o); }
void ResourceManager::registerTGUITexture(const std::string& n, const std::string& p, const LoadOptions& o) { registerResource(n, p, ResourceType::TGUITexture, o); }

void ResourceManager::registerResource(const std::string& name, const std::string& path, ResourceType type, const LoadOptions& options) {
    std::lock_guard<std::mutex> lock(m_pendingMutex);
    for (const auto& pending : m_pendingResources) {
        if (pending.name == name) return;
    }
    if (has(name)) return;
    PendingResource pending;
    pending.name = name; pending.path = path; pending.type = type;
    pending.options = options; pending.loaded = false;
    pending.addedAt = std::chrono::steady_clock::now();
    m_pendingResources.push_back(pending);
}

int ResourceManager::loadAllPending(bool async) {
    if (async) {
        auto future = loadAllPendingAsync();
        return future.get();
    }

    std::vector<PendingResource> pendingResources;
    {
        std::lock_guard<std::mutex> lock(m_pendingMutex);
        pendingResources = m_pendingResources;
        if (pendingResources.empty()) return 0;
        m_loadProgress.totalItems = static_cast<int>(pendingResources.size());
        m_loadProgress.loadedItems = 0;
        m_loadProgress.failedItems = 0;
        m_loadProgress.startTime = std::chrono::steady_clock::now();
    }

    int loaded = 0;

    for (const auto& pending : pendingResources) {
        if (pending.loaded || has(pending.name)) {
            m_loadProgress.loadedItems++;
            continue;
        }

        {
            std::lock_guard<std::mutex> lock(m_loadProgressMutex);
            m_loadProgress.currentFile = pending.path;
        }

        bool success = false;
        switch (pending.type) {
            case ResourceType::Texture: success = loadTexture(pending.name, pending.path, pending.options); break;
            case ResourceType::Font: success = loadFont(pending.name, pending.path, pending.options); break;
            case ResourceType::SoundBuffer: success = loadSoundBuffer(pending.name, pending.path, pending.options); break;
            case ResourceType::Music: success = loadMusic(pending.name, pending.path, pending.options); break;
            case ResourceType::Image: success = loadImage(pending.name, pending.path, pending.options); break;
            case ResourceType::JSON: success = loadJSON(pending.name, pending.path, pending.options); break;
            case ResourceType::Map: success = loadMap(pending.name, pending.path, pending.options); break;
            case ResourceType::AudioEngineSound: success = loadAudioEngineSound(pending.name, pending.path, pending.options); break;
            case ResourceType::AudioEngineMusic: success = loadAudioEngineMusic(pending.name, pending.path, pending.options); break;
            case ResourceType::Video: success = loadVideo(pending.name, pending.path, pending.options); break;
            case ResourceType::TGUIFont: success = loadTGUIFont(pending.name, pending.path, pending.options); break;
            case ResourceType::TGUITexture: success = loadTGUITexture(pending.name, pending.path, pending.options); break;
            default: break;
        }

        {
            std::lock_guard<std::mutex> lock(m_pendingMutex);
            auto current = std::find_if(m_pendingResources.begin(), m_pendingResources.end(),
                [&](const PendingResource& entry) {
                    return entry.name == pending.name && entry.path == pending.path &&
                           entry.addedAt == pending.addedAt;
                });
            if (current != m_pendingResources.end()) current->loaded = success;
        }
        m_loadProgress.loadedItems++;

        if (success) {
            loaded++;
        } else {
            m_loadProgress.failedItems++;
            std::cerr << "[ResourceManager] Failed to load: " << pending.name << " from " << pending.path << std::endl;
        }
    }

    {
        std::lock_guard<std::mutex> lock(m_loadProgressMutex);
        m_loadProgress.currentFile.clear();
    }
    return loaded;
}

std::future<int> ResourceManager::loadAllPendingAsync() {
    return std::async(std::launch::async, [this]() { return loadAllPending(false); });
}

float ResourceManager::getLoadingProgress() const {
    if (m_loadProgress.totalItems == 0) return 1.0f;
    return static_cast<float>(m_loadProgress.loadedItems) / static_cast<float>(m_loadProgress.totalItems);
}

std::string ResourceManager::getCurrentLoadingFile() const {
    std::lock_guard<std::mutex> lock(m_loadProgressMutex);
    return m_loadProgress.currentFile;
}

int ResourceManager::getLoadedCount() const { return m_loadProgress.loadedItems; }
int ResourceManager::getTotalPendingCount() const { std::lock_guard<std::mutex> lock(m_pendingMutex); return static_cast<int>(m_pendingResources.size()); }
int ResourceManager::getFailedCount() const { return m_loadProgress.failedItems; }
bool ResourceManager::isAllLoaded() const { if (m_loadProgress.totalItems == 0) return true; return m_loadProgress.loadedItems >= m_loadProgress.totalItems; }
void ResourceManager::clearPending() { std::lock_guard<std::mutex> lock(m_pendingMutex); m_pendingResources.clear(); m_loadProgress.totalItems = 0; m_loadProgress.loadedItems = 0; m_loadProgress.failedItems = 0; }

} // namespace win