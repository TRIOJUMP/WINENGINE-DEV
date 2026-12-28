// win/Utils/SaveManager.hpp
#pragma once

#include <nlohmann/json.hpp>
#include <SimpleIni.h>
#include <SFML/System/Vector2.hpp>
#include <SFML/Graphics/Color.hpp>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <deque>
#include <future>
#include <atomic>
#include <thread>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <filesystem>
#include <random>

// Protection
#include <zstd.h>
#include <openssl/evp.h>
#include <openssl/sha.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

namespace fs = std::filesystem;

namespace win {

// Forward declarations
class EntityManager;
class Camera2D;
class EventBus;

// =========================================================
// ÉNUMÉRATIONS
// =========================================================
enum class EncryptionType { None, AES128, AES256 };
enum class CompressionType { None, Zstd, ZstdMax };
enum class HashType { SHA256, SHA3_256, HMAC_SHA256 };
enum class RetentionPolicy { KeepNone, KeepLast, KeepDaily, KeepWeekly, KeepMonthly };
enum class SaveMode { Normal, Async, Diff };
enum class SaveSlotType { Auto, Quick, Manual, Checkpoint };
enum class SlotState { Empty, Occupied, Corrupted, Locked };
enum class ExportFormat { JSON, INI, Binary, Encrypted };
enum class SaveFormat { JSON, INI, Binary }; // Nouveau : Format de sauvegarde actif

// =========================================================
// STRUCTURES
// =========================================================
struct SaveMetadata {
    std::string saveName;
    std::string timestamp;
    int version = 1;
    int playtimeSeconds = 0;
    int playerLevel = 1;
    std::string playerName;
    std::string thumbnail;
    float fileSizeMB = 0.f;
    std::string checksum;
    std::string hmacSignature;
    SaveSlotType slotType = SaveSlotType::Manual;
    SlotState state = SlotState::Empty;
    uint64_t saveCounter = 0;
    std::string machineId;
    std::string sessionId;
    nlohmann::json customData;
    float compressionRatio = 1.f;
    HashType hashType = HashType::HMAC_SHA256;
    std::chrono::system_clock::time_point lastModified;

    std::string getFormattedPlaytime() const {
        int h = playtimeSeconds / 3600;
        int m = (playtimeSeconds % 3600) / 60;
        int s = playtimeSeconds % 60;
        char buf[32];
        snprintf(buf, sizeof(buf), "%02d:%02d:%02d", h, m, s);
        return std::string(buf);
    }
    std::string getFormattedDate() const { return timestamp; }
};

struct RetentionRule {
    RetentionPolicy policy;
    int value;
};

struct ChunkData {
    std::string chunkId;
    nlohmann::json data;
    std::string checksum;
    std::string hmacSignature;
    std::chrono::system_clock::time_point lastModified;
    size_t compressedSize = 0;
    size_t originalSize = 0;
};

struct SaveProgress {
    float percent = 0.f;
    std::string currentStep;
    bool completed = false;
    bool error = false;
    std::string errorMessage;
};

// =========================================================
// SAVE MANAGER
// =========================================================
class SaveManager {
private:
    // Données principales
    nlohmann::json m_data;
    nlohmann::json m_diffData;
    std::string m_filePath;
    int m_currentVersion = 1;
    SaveMode m_saveMode = SaveMode::Normal;
    SaveFormat m_saveFormat = SaveFormat::JSON;
    int m_jsonIndent = -1; // -1 pour minifié, 4 pour Pretty Print

    // Slots
    static constexpr int MAX_SLOTS = 20;
    struct SlotInfo {
        int slotNumber = -1;
        std::string filePath;
        SaveMetadata metadata;
        bool isOccupied = false;
    };
    SlotInfo m_slots[MAX_SLOTS];
    int m_currentSlot = -1;

    // Sécurité
    EncryptionType m_encryptionType = EncryptionType::AES256;
    HashType m_hashType = HashType::HMAC_SHA256;
    CompressionType m_compressionType = CompressionType::Zstd;
    std::string m_encryptionKey;
    std::string m_hmacKey;
    std::string m_machineId;
    std::string m_sessionId;
    std::vector<unsigned char> m_salt;
    int m_zstdCompressionLevel = 3;
    int m_pbkdf2Iterations = 100000;
    uint64_t m_saveCounter = 0;
    bool m_protectionEnabled = true;
    std::string m_thumbnail;

    // Systèmes WinEngine (injectés, optionnels)
    EventBus* m_eventBus = nullptr;

    // Gestion des sauvegardes
    std::vector<RetentionRule> m_retentionRules;
    std::string m_gameName;
    std::string m_savesDirectory;
    std::string m_backupDirectory;
    int m_maxAutoBackups = 5;

    // Undo/Redo
    std::deque<nlohmann::json> m_undoStack;
    std::deque<nlohmann::json> m_redoStack;
    static constexpr size_t MAX_UNDO_SIZE = 50;

    // Chunks
    std::unordered_map<std::string, ChunkData> m_chunks;
    std::string m_chunksDirectory;
    std::string m_exportDirectory;

    // Métadonnées
    nlohmann::json m_metadata;

    // Auto-save
    bool m_autoSaveEnabled = false;
    float m_autoSaveInterval = 60.f;
    float m_autoSaveTimer = 0.f;
    bool m_autoSaveOnSceneChange = false;
    bool m_autoSaveOnDamage = false;
    bool m_autoSaveOnLevelUp = false;
    float m_minDamageForAutoSave = 10.f;

    // Debounced save
    float m_debounceDelay = 0.f;
    float m_debounceTimer = 0.f;
    bool m_debouncePending = false;
    nlohmann::json m_debounceData;

    // Hot Reloading (Scripting / Configs)
    bool m_hotReloadEnabled = false;
    float m_hotReloadInterval = 1.0f;
    float m_hotReloadTimer = 0.f;
    std::filesystem::file_time_type m_lastFileModTime;

    // États
    bool m_hasUnsavedChanges = false;
    bool m_isSaving = false;
    bool m_isLoading = false;
    std::atomic<bool> m_cancelAsync{false};
    std::future<bool> m_asyncSaveFuture;

    // Callbacks
    std::function<void(bool, const std::string&)> m_onSaveComplete;
    std::function<void(bool, const std::string&)> m_onLoadComplete;
    std::function<void(float, const std::string&)> m_onProgress;
    std::function<void(int, nlohmann::json&)> m_upgradeCallback;
    std::function<void(const std::string&)> m_onError;
    std::function<void(const std::string&)> m_onTamperDetected;
    std::function<void(int, const SaveMetadata&)> m_onSlotUpdated;
    std::function<void()> m_onHotReload; // Callback appelé lors d'un hot reload réussi

    // Protection des données
    std::vector<std::string> m_protectedKeys;
    std::vector<std::string> m_readOnlyKeys;
    bool m_allowPlayerModify = false;

    // Statistiques
    struct CompressionStats {
        size_t totalOriginalBytes = 0;
        size_t totalCompressedBytes = 0;
        float averageRatio = 1.f;
    } m_compressionStats;

    // =========================================================
    // MÉTHODES PRIVÉES
    // =========================================================
    std::string getTimestamp() const;
    std::string getStandardSavePath() const;
    void enforceRetentionPolicy();
    void pushUndoState();

    // Updates
    void autoSaveCheck(float dt);
    void debouncedSaveCheck(float dt);
    void hotReloadCheck(float dt);

    void generateMachineId();
    void generateSessionId();
    void publishEvent(const std::string& name, const nlohmann::json& data = {});

    // Hachage
    std::string computeHash(const std::string& data);
    std::string computeHashSHA256(const std::string& data);
    std::string computeHashSHA3_256(const std::string& data);
    std::string computeHMAC(const std::string& data, const std::string& key);
    bool verifyHMAC(const std::string& data, const std::string& signature, const std::string& key);

    // Protection anti-triche
    std::string createProtectedSaveData(const nlohmann::json& data);
    bool verifyProtectedSaveData(const std::string& protectedData, nlohmann::json& outData);
    bool detectTampering(const std::string& filePath);
    bool createBackupFile(const std::string& filePath);
    bool restoreBackupFile(const std::string& filePath);

    // Dérivation de clé
    std::vector<unsigned char> deriveKey(const std::string& password,
                                          const std::vector<unsigned char>& salt,
                                          size_t keyLength);
    std::vector<unsigned char> generateSalt(size_t length = 32);

    // Chiffrement
    std::string encryptAES(const std::string& plaintext, const std::string& password);
    std::string decryptAES(const std::string& ciphertext, const std::string& password);

    // Compression
    std::string compressZstd(const std::string& data, int level = 3);
    std::string decompressZstd(const std::string& data);

    // Sauvegarde interne
    bool performSave(const std::string& path, const nlohmann::json& data,
                     SaveProgress* progress = nullptr);
    nlohmann::json performLoad(const std::string& path, SaveProgress* progress = nullptr);
    void createDirectory(const std::string& path);

public:
    SaveManager();
    explicit SaveManager(const std::string& filePath);
    ~SaveManager();

    // =========================================================
    // INITIALISATION ET CONFIGURATION
    // =========================================================
    void setFilePath(const std::string& filePath);
    void setStandardPaths(const std::string& gameName);
    void setSaveMode(SaveMode mode);
    void setSaveFormat(SaveFormat format);
    void setJsonIndent(int indent); // Active le Pretty Print (ex: 4) ou compact (-1)
    void setVersion(int version);
    void setEncryption(EncryptionType type, const std::string& key);
    void setHashType(HashType type);
    void setCompression(CompressionType type);
    void setZstdCompressionLevel(int level);
    void setPbkdf2Iterations(int iterations);

    // Boucle de mise à jour globale
    void update(float dt);

    // Injection systèmes WinEngine
    void setEventBus(EventBus& bus) { m_eventBus = &bus; }

    // Protection
    void enableProtection(bool enable);
    bool isProtectionEnabled() const { return m_protectionEnabled; }
    void setEncryptionKey(const std::string& key);
    void setHMACKey(const std::string& key);
    void setProtectionKeys(const std::string& encryptionKey, const std::string& hmacKey);
    void setOnTamperDetected(std::function<void(const std::string&)> callback);

    // =========================================================
    // VERSIONING
    // =========================================================
    void onUpgrade(std::function<void(int, nlohmann::json&)> callback);
    bool upgradeData(nlohmann::json& data, int fromVersion, int toVersion);

    // =========================================================
    // GESTION DES SLOTS
    // =========================================================
    void setSlotsDirectory(const std::string& directory);
    std::string getSlotPath(int slot) const;
    void refreshSlots();

    bool saveSlot(int slot, const std::string& name = "",
                  SaveSlotType type = SaveSlotType::Manual);
    bool loadSlot(int slot);
    bool deleteSlot(int slot);
    bool hasSlot(int slot) const;
    bool isSlotOccupied(int slot) const;
    bool isSlotCorrupted(int slot) const;

    SlotState getSlotState(int slot) const;
    SaveMetadata getSlotMetadata(int slot) const;
    std::vector<SaveMetadata> listSaves() const;
    std::vector<SaveMetadata> listSavesWithMetadata() const;
    int getCurrentSlot() const { return m_currentSlot; }
    int getFreeSlot() const;
    int getLastSlot() const;
    int getSlotCount() const { return MAX_SLOTS; }

    void quickSave();
    bool quickLoad();
    void autoSave();
    bool autoLoad();

    // =========================================================
    // SAUVEGARDE PRINCIPALE
    // =========================================================
    bool save();
    bool load();
    bool saveAs(const std::string& filePath);
    bool loadFrom(const std::string& filePath);
    bool saveWithProgress(std::function<void(float, const std::string&)> onProgress);
    bool loadWithProgress(std::function<void(float, const std::string&)> onProgress);
    std::future<bool> saveAsync();
    std::future<bool> loadAsync();
    void cancelAsync();
    bool isSaving() const { return m_isSaving; }
    bool isLoading() const { return m_isLoading; }

    void beginDiff();
    void endDiff();
    bool saveDiff();
    bool applyDiff();
    void clearDiff();

    // =========================================================
    // TIMERS ET AUTOMATISATIONS
    // =========================================================
    void enableAutoSave(float intervalSeconds = 60.f);
    void disableAutoSave();
    void setAutoSaveOnSceneChange(bool enabled);
    void setAutoSaveOnDamage(bool enabled, float minDamage = 10.f);
    void setAutoSaveOnLevelUp(bool enabled);

    void enableDebouncedSave(float delaySeconds);
    void disableDebouncedSave();
    void triggerDebouncedSave();

    // Hot Reloading (Rechargement automatique sur modification de fichier)
    void enableHotReloading(bool enable, float intervalSeconds = 1.0f);
    void setOnHotReload(std::function<void()> callback);

    // =========================================================
    // UNDO / REDO
    // =========================================================
    void saveUndoState();
    bool undo();
    bool redo();
    bool canUndo() const { return !m_undoStack.empty(); }
    bool canRedo() const { return !m_redoStack.empty(); }
    void clearUndoHistory();

    // =========================================================
    // CHUNKS
    // =========================================================
    void setChunksDirectory(const std::string& directory);
    bool saveChunk(const std::string& chunkId, const nlohmann::json& data);
    nlohmann::json loadChunk(const std::string& chunkId);
    bool hasChunk(const std::string& chunkId) const;
    void deleteChunk(const std::string& chunkId);
    void clearChunks();
    void saveAllChunks();
    void loadAllChunks();
    std::vector<std::string> listChunks() const;
    CompressionStats getCompressionStats() const { return m_compressionStats; }

    // =========================================================
    // INTÉGRATION ENTITÉS / CAMÉRA
    // =========================================================
    void saveEntities(EntityManager& entities, const std::string& key = "entities");
    void loadEntities(EntityManager& entities, const std::string& key = "entities");
    void saveCamera(Camera2D& camera);
    void loadCamera(Camera2D& camera);
    void savePreferences(const std::string& filePath);
    void loadPreferences(const std::string& filePath);

    // =========================================================
    // MÉTADONNÉES
    // =========================================================
    void setMetadata(const std::string& key, const nlohmann::json& value);
    nlohmann::json getMetadata(const std::string& key,
                               const nlohmann::json& defaultValue = nullptr);
    bool hasMetadata(const std::string& key) const;
    void setThumbnail(const std::string& base64Image);
    std::string getThumbnail() const;
    void setPlaytime(int seconds);
    int getPlaytime() const;
    void incrementPlaytime(float dt);

    // =========================================================
    // DONNÉES PRINCIPALES (TOUS TYPES SUPPORTÉS)
    // =========================================================
    void set(const std::string& key, const nlohmann::json& value);
    nlohmann::json get(const std::string& key, const nlohmann::json& defaultValue = nullptr);
    bool has(const std::string& key) const;
    void remove(const std::string& key);
    void clear();
    bool isEmpty() const;

    // Types de base
    void setBool(const std::string& key, bool value);
    bool getBool(const std::string& key, bool defaultValue = false);
    void setInt(const std::string& key, int value);
    int getInt(const std::string& key, int defaultValue = 0);
    void setFloat(const std::string& key, float value);
    float getFloat(const std::string& key, float defaultValue = 0.f);
    void setDouble(const std::string& key, double value);
    double getDouble(const std::string& key, double defaultValue = 0.0);
    void setString(const std::string& key, const std::string& value);
    std::string getString(const std::string& key, const std::string& defaultValue = "");

    // SFML
    void setVector2(const std::string& key, float x, float y);
    void setVector2(const std::string& key, const sf::Vector2f& vec);
    sf::Vector2f getVector2(const std::string& key, const sf::Vector2f& defaultValue = {0.f, 0.f});

    void setColor(const std::string& key, uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
    void setColor(const std::string& key, const sf::Color& color);
    sf::Color getColor(const std::string& key, const sf::Color& defaultValue = sf::Color::White);

    // Tableaux
    void setArray(const std::string& key, const std::vector<std::string>& values);
    std::vector<std::string> getArray(const std::string& key) const;

    void setIntArray(const std::string& key, const std::vector<int>& values);
    std::vector<int> getIntArray(const std::string& key) const;

    void setFloatArray(const std::string& key, const std::vector<float>& values);
    std::vector<float> getFloatArray(const std::string& key) const;

    void setVector2Array(const std::string& key, const std::vector<sf::Vector2f>& values);
    std::vector<sf::Vector2f> getVector2Array(const std::string& key) const;

    void setBoolArray(const std::string& key, const std::vector<bool>& values);
    std::vector<bool> getBoolArray(const std::string& key) const;

    // Maps
    void setMap(const std::string& key, const std::unordered_map<std::string, int>& values);
    std::unordered_map<std::string, int> getMap(const std::string& key) const;

    void setStringMap(const std::string& key,
                      const std::unordered_map<std::string, std::string>& values);
    std::unordered_map<std::string, std::string> getStringMap(const std::string& key) const;

    void setFloatMap(const std::string& key, const std::unordered_map<std::string, float>& values);
    std::unordered_map<std::string, float> getFloatMap(const std::string& key) const;

    // Nested
    void setObject(const std::string& key, const nlohmann::json& object);
    nlohmann::json getObject(const std::string& key) const;

    // =========================================================
    // PROTECTION DES DONNÉES
    // =========================================================
    void protectKey(const std::string& key);
    void unprotectKey(const std::string& key);
    bool isProtected(const std::string& key) const;
    void setReadOnly(const std::string& key, bool readOnly);
    bool isReadOnly(const std::string& key) const;
    void setAllowPlayerModify(bool allow);
    bool getAllowPlayerModify() const;
    bool setIfAllowed(const std::string& key, const nlohmann::json& value);

    // =========================================================
    // VALIDATION
    // =========================================================
    bool verifyIntegrity();
    bool validate() const;
    void repair();
    std::string getFileChecksum();
    bool verifySlotIntegrity(int slot);

    // =========================================================
    // BACKUP
    // =========================================================
    bool createBackup();
    bool restoreBackup();
    bool hasBackup() const;
    void setMaxAutoBackups(int max) { m_maxAutoBackups = max; }

    // =========================================================
    // IMPORT / EXPORT
    // =========================================================
    std::string exportToJson(bool pretty = true) const;
    std::string exportToIni() const;
    std::vector<uint8_t> exportToBinary() const;
    std::string exportToEncrypted() const;

    bool importFromJson(const std::string& json);
    bool importFromIni(const std::string& ini);
    bool importFromBinary(const std::vector<uint8_t>& data);
    bool importFromEncrypted(const std::string& encrypted);

    bool exportToFile(const std::string& path, ExportFormat format = ExportFormat::JSON);
    bool importFromFile(const std::string& path);

    bool exportSlot(int slot, const std::string& path, ExportFormat format = ExportFormat::JSON);
    bool importToSlot(int slot, const std::string& path);

    // =========================================================
    // CALLBACKS
    // =========================================================
    void setOnSaveComplete(std::function<void(bool, const std::string&)> callback);
    void setOnLoadComplete(std::function<void(bool, const std::string&)> callback);
    void setOnProgress(std::function<void(float, const std::string&)> callback);
    void setOnError(std::function<void(const std::string&)> callback);
    void setOnSlotUpdated(std::function<void(int, const SaveMetadata&)> callback);

    // =========================================================
    // CLOUD
    // =========================================================
    bool uploadToCloud(const std::string& url, const std::string& token);
    bool downloadFromCloud(const std::string& url, const std::string& token);

    // =========================================================
    // UTILITAIRES
    // =========================================================
    bool isModified() const { return m_hasUnsavedChanges; }
    void markAsSaved() { m_hasUnsavedChanges = false; }
    void markAsModified() { m_hasUnsavedChanges = true; }
    size_t getSize() const;
    size_t getRawSize() const;
    void printContents() const;
    nlohmann::json& getData() { return m_data; }
    const nlohmann::json& getData() const { return m_data; }
    std::string getCurrentTimestamp() const { return getTimestamp(); }
    void showSaveUI();
    void showLoadUI();
    std::string getFormattedTimestamp(int slot) const;
};

} // namespace win
