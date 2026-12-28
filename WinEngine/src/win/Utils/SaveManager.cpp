// win/Utils/SaveManager.cpp
#include "win/Utils/SaveManager.hpp"
// Supposons que ces headers existent dans votre moteur
// #include <win/Entity/EntityManager.hpp>
// #include <win/Graphics/Camera2D.hpp>
// #include <win/Core/EventBus.hpp>

#include <chrono>
#include <random>
#include <cstring>
#include <thread>

namespace win {

// =========================================================
// CONSTRUCTEURS
// =========================================================
SaveManager::SaveManager() : m_filePath("save.json") {
    setStandardPaths("WinEngine");
    generateMachineId();
    generateSessionId();
}

SaveManager::SaveManager(const std::string& filePath) : m_filePath(filePath) {
    setStandardPaths("WinEngine");
    generateMachineId();
    generateSessionId();
}

SaveManager::~SaveManager() {
    if (m_autoSaveEnabled && m_hasUnsavedChanges) save();
    cancelAsync();
}

// =========================================================
// INITIALISATION & CONFIGURATION
// =========================================================
void SaveManager::setFilePath(const std::string& filePath) { m_filePath = filePath; }

void SaveManager::setStandardPaths(const std::string& gameName) {
    m_gameName = gameName;
#ifdef _WIN32
    const char* appdata = std::getenv("APPDATA");
    if (appdata) {
        m_savesDirectory = std::string(appdata) + "/" + gameName + "/Saves/";
        m_backupDirectory = std::string(appdata) + "/" + gameName + "/Backups/";
        m_chunksDirectory = std::string(appdata) + "/" + gameName + "/Chunks/";
        m_exportDirectory = std::string(appdata) + "/" + gameName + "/Exports/";
    } else {
        m_savesDirectory = "./saves/";
        m_backupDirectory = "./backups/";
        m_chunksDirectory = "./chunks/";
        m_exportDirectory = "./exports/";
    }
#else
    m_savesDirectory = "./saves/";
    m_backupDirectory = "./backups/";
    m_chunksDirectory = "./chunks/";
    m_exportDirectory = "./exports/";
#endif
    fs::create_directories(m_savesDirectory);
    fs::create_directories(m_backupDirectory);
    fs::create_directories(m_chunksDirectory);
    fs::create_directories(m_exportDirectory);

    for (int i = 0; i < MAX_SLOTS; i++) {
        m_slots[i].slotNumber = i;
        m_slots[i].filePath = getSlotPath(i);
        m_slots[i].isOccupied = fs::exists(m_slots[i].filePath);
    }
    refreshSlots();
}

void SaveManager::setSaveMode(SaveMode mode) { m_saveMode = mode; }
void SaveManager::setSaveFormat(SaveFormat format) { m_saveFormat = format; }
void SaveManager::setJsonIndent(int indent) { m_jsonIndent = indent; }
void SaveManager::setVersion(int version) { m_currentVersion = version; }
void SaveManager::setEncryption(EncryptionType type, const std::string& key) {
    m_encryptionType = type;
    m_encryptionKey = key;
}
void SaveManager::setHashType(HashType type) { m_hashType = type; }
void SaveManager::setCompression(CompressionType type) { m_compressionType = type; }
void SaveManager::setZstdCompressionLevel(int level) { m_zstdCompressionLevel = level; }
void SaveManager::setPbkdf2Iterations(int iterations) { m_pbkdf2Iterations = iterations; }

void SaveManager::generateMachineId() {
    std::hash<std::string> hasher;
    std::string machineInfo;
#ifdef _WIN32
    machineInfo += std::to_string(hasher(std::getenv("COMPUTERNAME") ? std::getenv("COMPUTERNAME") : "unknown"));
    machineInfo += std::to_string(hasher(std::getenv("USERNAME") ? std::getenv("USERNAME") : "unknown"));
#else
    machineInfo += std::to_string(hasher(std::getenv("HOSTNAME") ? std::getenv("HOSTNAME") : "unknown"));
    machineInfo += std::to_string(hasher(std::getenv("USER") ? std::getenv("USER") : "unknown"));
#endif
    m_machineId = computeHashSHA256(machineInfo).substr(0, 16);
}

void SaveManager::generateSessionId() {
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<uint64_t> dis;
    m_sessionId = computeHashSHA256(std::to_string(dis(gen)) + std::to_string(dis(gen))).substr(0, 16);
    m_saveCounter = 0;
}

void SaveManager::publishEvent(const std::string& name, const nlohmann::json& data) {
    // Si vous avez un EventBus impl�ment�
    // if (m_eventBus) m_eventBus->emit(name, data);
}

// =========================================================
// PROTECTION
// =========================================================
void SaveManager::enableProtection(bool enable) { m_protectionEnabled = enable; }
void SaveManager::setEncryptionKey(const std::string& key) { m_encryptionKey = key; refreshSlots(); }
void SaveManager::setHMACKey(const std::string& key) { m_hmacKey = key; refreshSlots(); }
void SaveManager::setProtectionKeys(const std::string& encKey, const std::string& hmacKey) {
    m_encryptionKey = encKey; m_hmacKey = hmacKey; refreshSlots();
}
void SaveManager::setOnTamperDetected(std::function<void(const std::string&)> callback) { m_onTamperDetected = callback; }

std::string SaveManager::computeHMAC(const std::string& data, const std::string& key) {
    unsigned char result[EVP_MAX_MD_SIZE];
    unsigned int resultLen = 0;
    HMAC(EVP_sha256(), key.c_str(), static_cast<int>(key.size()),
         reinterpret_cast<const unsigned char*>(data.c_str()), data.size(), result, &resultLen);
    std::stringstream ss;
    for (unsigned int i = 0; i < resultLen; i++) ss << std::hex << std::setw(2) << std::setfill('0') << (int)result[i];
    return ss.str();
}

bool SaveManager::verifyHMAC(const std::string& data, const std::string& signature, const std::string& key) {
    return computeHMAC(data, key) == signature;
}

std::string SaveManager::createProtectedSaveData(const nlohmann::json& data) {
    nlohmann::json protectedData;
    protectedData["_protected"] = true;
    protectedData["_version"] = m_currentVersion;
    protectedData["_saveCounter"] = ++m_saveCounter;
    protectedData["_machineId"] = m_machineId;
    protectedData["_sessionId"] = m_sessionId;
    protectedData["_timestamp"] = getTimestamp();
    protectedData["_checksum"] = "";
    protectedData["_hmac"] = "";
    protectedData["userData"] = data;

    std::string dataStr = data.dump();
    protectedData["_checksum"] = computeHashSHA256(dataStr);

    protectedData["_hmac"] = "";
    protectedData["_hmac"] = computeHMAC(protectedData.dump(), m_hmacKey);
    return protectedData.dump();
}

bool SaveManager::verifyProtectedSaveData(const std::string& protectedData, nlohmann::json& outData) {
    if (m_hmacKey.empty()) return false;   // sans cle, la signature ne prouve rien
    try {
        nlohmann::json j = nlohmann::json::parse(protectedData);
        if (!j.contains("_protected") || !j["_protected"].get<bool>()) return false;

        std::string storedHMAC = j["_hmac"].get<std::string>();
        j["_hmac"] = "";
        std::string dataToVerify = j.dump();

        if (!verifyHMAC(dataToVerify, storedHMAC, m_hmacKey)) {
            if (m_onTamperDetected) m_onTamperDetected("HMAC verification failed!");
            return false;
        }

        if (j.contains("userData") && j.contains("_checksum")) {
            std::string storedChecksum = j["_checksum"].get<std::string>();
            if (storedChecksum != computeHashSHA256(j["userData"].dump())) {
                if (m_onTamperDetected) m_onTamperDetected("Checksum mismatch!");
                return false;
            }
        }
        if (j.contains("userData")) { outData = j["userData"]; return true; }
        return false;
    } catch (...) {
        if (m_onTamperDetected) m_onTamperDetected("Failed to parse protected save data");
        return false;
    }
}

bool SaveManager::detectTampering(const std::string& filePath) {
    if (!fs::exists(filePath)) return false;
    nlohmann::json j = performLoad(filePath);
    if (j.empty()) return true;
    if (!m_protectionEnabled) return false;
    if (!j.contains("protectedData") || !j["protectedData"].is_string()) return true;
    nlohmann::json dummy;
    return !verifyProtectedSaveData(j["protectedData"].get<std::string>(), dummy);
}

// =========================================================
// HACHAGE & CRYPTO
// =========================================================
std::string SaveManager::computeHashSHA256(const std::string& data) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(data.c_str()), data.size(), hash);
    std::stringstream ss;
    for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    return ss.str();
}

std::string SaveManager::computeHashSHA3_256(const std::string& data) {
    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    unsigned char hash[EVP_MAX_MD_SIZE];
    unsigned int hashLen = 0;
    EVP_DigestInit_ex(ctx, EVP_sha3_256(), nullptr);
    EVP_DigestUpdate(ctx, data.c_str(), data.size());
    EVP_DigestFinal_ex(ctx, hash, &hashLen);
    EVP_MD_CTX_free(ctx);
    std::stringstream ss;
    for (unsigned int i = 0; i < hashLen; i++) ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    return ss.str();
}

std::string SaveManager::computeHash(const std::string& data) {
    switch (m_hashType) {
        case HashType::SHA256: return computeHashSHA256(data);
        case HashType::SHA3_256: return computeHashSHA3_256(data);
        case HashType::HMAC_SHA256: return computeHMAC(data, m_hmacKey);
        default: return computeHashSHA256(data);
    }
}

std::vector<unsigned char> SaveManager::deriveKey(const std::string& password, const std::vector<unsigned char>& salt, size_t keyLength) {
    std::vector<unsigned char> key(keyLength);
    PKCS5_PBKDF2_HMAC(password.c_str(), static_cast<int>(password.size()), salt.data(), static_cast<int>(salt.size()), m_pbkdf2Iterations, EVP_sha256(), static_cast<int>(keyLength), key.data());
    return key;
}

std::vector<unsigned char> SaveManager::generateSalt(size_t length) {
    std::vector<unsigned char> salt(length);
    RAND_bytes(salt.data(), static_cast<int>(length));
    return salt;
}

std::string SaveManager::encryptAES(const std::string& plaintext, const std::string& password) {
    if (plaintext.empty() || password.empty()) return plaintext;
    std::vector<unsigned char> salt = generateSalt(32), iv = generateSalt(16);
    size_t keyLength = (m_encryptionType == EncryptionType::AES128) ? 16 : 32;
    std::vector<unsigned char> key = deriveKey(password, salt, keyLength);

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    const EVP_CIPHER* cipher = (m_encryptionType == EncryptionType::AES128) ? EVP_aes_128_cbc() : EVP_aes_256_cbc();
    EVP_EncryptInit_ex(ctx, cipher, nullptr, key.data(), iv.data());

    std::vector<unsigned char> ciphertext(plaintext.size() + EVP_MAX_BLOCK_LENGTH);
    int outLen = 0, finalLen = 0;
    EVP_EncryptUpdate(ctx, ciphertext.data(), &outLen, reinterpret_cast<const unsigned char*>(plaintext.c_str()), static_cast<int>(plaintext.size()));
    EVP_EncryptFinal_ex(ctx, ciphertext.data() + outLen, &finalLen);
    outLen += finalLen;
    EVP_CIPHER_CTX_free(ctx);

    std::string result;
    result.append(reinterpret_cast<const char*>(salt.data()), salt.size());
    result.append(reinterpret_cast<const char*>(iv.data()), iv.size());
    result.append(reinterpret_cast<const char*>(ciphertext.data()), outLen);
    return result;
}

std::string SaveManager::decryptAES(const std::string& ciphertext, const std::string& password) {
    if (ciphertext.empty() || password.empty() || ciphertext.size() < 48) return ciphertext;
    std::vector<unsigned char> salt(ciphertext.begin(), ciphertext.begin() + 32);
    std::vector<unsigned char> iv(ciphertext.begin() + 32, ciphertext.begin() + 48);
    std::string encryptedData = ciphertext.substr(48);

    size_t keyLength = (m_encryptionType == EncryptionType::AES128) ? 16 : 32;
    std::vector<unsigned char> key = deriveKey(password, salt, keyLength);

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    const EVP_CIPHER* cipher = (m_encryptionType == EncryptionType::AES128) ? EVP_aes_128_cbc() : EVP_aes_256_cbc();
    EVP_DecryptInit_ex(ctx, cipher, nullptr, key.data(), iv.data());

    std::vector<unsigned char> plaintext(encryptedData.size());
    int outLen = 0, finalLen = 0;
    EVP_DecryptUpdate(ctx, plaintext.data(), &outLen, reinterpret_cast<const unsigned char*>(encryptedData.data()), static_cast<int>(encryptedData.size()));
    EVP_DecryptFinal_ex(ctx, plaintext.data() + outLen, &finalLen);
    outLen += finalLen;
    EVP_CIPHER_CTX_free(ctx);

    return std::string(reinterpret_cast<const char*>(plaintext.data()), outLen);
}

// =========================================================
// COMPRESSION
// =========================================================
std::string SaveManager::compressZstd(const std::string& data, int level) {
    if (data.empty()) return data;
    size_t compressedBound = ZSTD_compressBound(data.size());
    std::vector<char> compressed(compressedBound);
    size_t compressedSize = ZSTD_compress(compressed.data(), compressedBound, data.data(), data.size(), level);
    if (ZSTD_isError(compressedSize)) return data;

    m_compressionStats.totalOriginalBytes += data.size();
    m_compressionStats.totalCompressedBytes += compressedSize;
    m_compressionStats.averageRatio = static_cast<float>(m_compressionStats.totalCompressedBytes) / m_compressionStats.totalOriginalBytes;

    std::string result;
    result.push_back('Z'); result.push_back('S');
    result.append(reinterpret_cast<const char*>(&compressedSize), sizeof(compressedSize));
    result.append(compressed.data(), compressedSize);
    return result;
}

std::string SaveManager::decompressZstd(const std::string& data) {
    if (data.size() < 2 || data[0] != 'Z' || data[1] != 'S') return data;
    size_t compressedSize;
    std::memcpy(&compressedSize, data.data() + 2, sizeof(compressedSize));
    unsigned long long decompressedSize = ZSTD_getFrameContentSize(data.data() + 2 + sizeof(compressedSize), compressedSize);
    if (decompressedSize == ZSTD_CONTENTSIZE_ERROR || decompressedSize == ZSTD_CONTENTSIZE_UNKNOWN) decompressedSize = data.size() * 4;

    std::vector<char> decompressed(decompressedSize);
    size_t result = ZSTD_decompress(decompressed.data(), decompressedSize, data.data() + 2 + sizeof(compressedSize), compressedSize);
    if (ZSTD_isError(result)) return data;
    return std::string(decompressed.data(), result);
}

// =========================================================
// IO FICHIER INTERNE
// =========================================================
bool SaveManager::performSave(const std::string& path, const nlohmann::json& data, SaveProgress* progress) {
    try {
        if (progress && m_onProgress) m_onProgress(10.f, "Preparing...");

        std::string rawString;

        // S�lection du format de g�n�ration
        if (m_saveFormat == SaveFormat::JSON) {
            rawString = data.dump(m_jsonIndent);
        }
        else if (m_saveFormat == SaveFormat::INI) {
            CSimpleIniA ini;
            ini.SetUnicode();
            for (auto& [key, val] : data.items()) {
                if (val.is_number()) ini.SetDoubleValue("SaveData", key.c_str(), val.get<double>());
                else if (val.is_boolean()) ini.SetBoolValue("SaveData", key.c_str(), val.get<bool>());
                else ini.SetValue("SaveData", key.c_str(), val.is_string() ? val.get<std::string>().c_str() : val.dump().c_str());
            }
            std::string iniOutput;
            ini.Save(iniOutput);
            rawString = iniOutput;
        }
        else if (m_saveFormat == SaveFormat::Binary) {
            std::vector<uint8_t> bin = nlohmann::json::to_msgpack(data);
            rawString = std::string(reinterpret_cast<const char*>(bin.data()), bin.size());
        }

        if (progress && m_onProgress) m_onProgress(30.f, "Compressing...");
        if (m_compressionType == CompressionType::Zstd || m_compressionType == CompressionType::ZstdMax) {
            int level = (m_compressionType == CompressionType::ZstdMax) ? 22 : m_zstdCompressionLevel;
            rawString = compressZstd(rawString, level);
        }
        if (progress && m_onProgress) m_onProgress(60.f, "Encrypting...");
        if (m_encryptionType != EncryptionType::None && !m_encryptionKey.empty()) {
            rawString = encryptAES(rawString, m_encryptionKey);
        }
        if (progress && m_onProgress) m_onProgress(80.f, "Writing...");
        std::ofstream file(path, std::ios::binary);
        if (!file.is_open()) {
            if (m_onError) m_onError("Cannot open file: " + path);
            return false;
        }
        file.write(rawString.c_str(), rawString.size());
        file.close();
        if (progress && m_onProgress) m_onProgress(100.f, "Complete!");
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(std::string("Save error: ") + e.what());
        if (progress) progress->error = true;
        return false;
    }
}

nlohmann::json SaveManager::performLoad(const std::string& path, SaveProgress* progress) {
    try {
        if (progress && m_onProgress) m_onProgress(10.f, "Reading...");
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open()) {
            if (m_onError) m_onError("Cannot open file: " + path);
            return nlohmann::json();
        }
        std::string rawString((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        file.close();

        if (progress && m_onProgress) m_onProgress(40.f, "Decrypting...");
        if (m_encryptionType != EncryptionType::None && !m_encryptionKey.empty()) {
            rawString = decryptAES(rawString, m_encryptionKey);
        }
        if (progress && m_onProgress) m_onProgress(70.f, "Decompressing...");
        if (rawString.size() >= 2 && rawString[0] == 'Z' && rawString[1] == 'S') {
            rawString = decompressZstd(rawString);
        }
        if (progress && m_onProgress) m_onProgress(90.f, "Parsing...");

        nlohmann::json loadedData;
        if (m_saveFormat == SaveFormat::JSON) {
            loadedData = nlohmann::json::parse(rawString);
        }
        else if (m_saveFormat == SaveFormat::INI) {
            CSimpleIniA ini;
            ini.SetUnicode();
            if (ini.LoadData(rawString) >= 0) {
                CSimpleIniA::TNamesDepend keys;
                ini.GetAllKeys("SaveData", keys);
                for (const auto& key : keys) {
                    std::string val = ini.GetValue("SaveData", key.pItem, "");
                    try { loadedData[key.pItem] = nlohmann::json::parse(val); }
                    catch(...) { loadedData[key.pItem] = val; }
                }
            }
        }
        else if (m_saveFormat == SaveFormat::Binary) {
            std::vector<uint8_t> bin(rawString.begin(), rawString.end());
            loadedData = nlohmann::json::from_msgpack(bin);
        }

        return loadedData;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(std::string("Load error: ") + e.what());
        if (progress) progress->error = true;
        return nlohmann::json();
    }
}

std::string SaveManager::getTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

std::string SaveManager::getFormattedTimestamp(int slot) const {
    SaveMetadata meta = getSlotMetadata(slot);
    return meta.timestamp.empty() ? "N/A" : meta.timestamp;
}

std::string SaveManager::getStandardSavePath() const { return m_savesDirectory; }

// =========================================================
// SLOTS
// =========================================================
void SaveManager::setSlotsDirectory(const std::string& directory) {
    m_savesDirectory = directory;
    fs::create_directories(m_savesDirectory);
    for (int i = 0; i < MAX_SLOTS; i++) {
        m_slots[i].filePath = getSlotPath(i);
        m_slots[i].isOccupied = fs::exists(m_slots[i].filePath);
    }
    refreshSlots();
}

std::string SaveManager::getSlotPath(int slot) const { return m_savesDirectory + "slot_" + std::to_string(slot) + ".sav"; }

void SaveManager::refreshSlots() {
    for (int i = 0; i < MAX_SLOTS; i++) {
        m_slots[i].slotNumber = i;
        m_slots[i].filePath = getSlotPath(i);
        if (fs::exists(m_slots[i].filePath)) {
            m_slots[i].isOccupied = true;
            m_slots[i].metadata = getSlotMetadata(i);
            m_slots[i].metadata.state = (m_slots[i].metadata.state == SlotState::Corrupted) ? SlotState::Corrupted : SlotState::Occupied;
        } else {
            m_slots[i].isOccupied = false;
            m_slots[i].metadata = SaveMetadata();
            m_slots[i].metadata.state = SlotState::Empty;
        }
    }
}

bool SaveManager::saveSlot(int slot, const std::string& name, SaveSlotType type) {
    if (slot < 0 || slot >= MAX_SLOTS) {
        if (m_onError) m_onError("Invalid slot number");
        return false;
    }
    if (m_protectionEnabled && m_hmacKey.empty()) {
        const char* err = "SaveManager: protection active sans cle HMAC, appelez setProtectionKeys()";
        std::cerr << err << std::endl;
        if (m_onError) m_onError(err);
        return false;
    }
    if (fs::exists(m_slots[slot].filePath) &&
        !createBackupFile(m_slots[slot].filePath)) return false;

    nlohmann::json saveFile;
    saveFile["version"] = m_currentVersion;
    saveFile["timestamp"] = getTimestamp();
    saveFile["slot"] = slot;
    saveFile["slotName"] = name.empty() ? ("Slot " + std::to_string(slot)) : name;
    saveFile["slotType"] = static_cast<int>(type);
    saveFile["playtime"] = getPlaytime();
    saveFile["playerLevel"] = getInt("player_level", 1);
    saveFile["playerName"] = getString("player_name", "Player");
    saveFile["saveCounter"] = m_saveCounter;
    saveFile["machineId"] = m_machineId;
    saveFile["sessionId"] = m_sessionId;

    if (!m_thumbnail.empty()) saveFile["thumbnail"] = m_thumbnail;
    if (m_protectionEnabled) saveFile["protectedData"] = createProtectedSaveData(m_data);
    else saveFile["data"] = m_data;
    saveFile["metadata"] = m_metadata;

    bool result = performSave(m_slots[slot].filePath, saveFile);
    if (result) {
        m_currentSlot = slot;
        m_slots[slot].isOccupied = true;
        m_slots[slot].metadata = getSlotMetadata(slot);
        m_hasUnsavedChanges = false;
        if (m_onSlotUpdated) m_onSlotUpdated(slot, m_slots[slot].metadata);
        if (m_onSaveComplete) m_onSaveComplete(true, m_slots[slot].filePath);
    }
    return result;
}

bool SaveManager::loadSlot(int slot) {
    if (slot < 0 || slot >= MAX_SLOTS || !fs::exists(m_slots[slot].filePath)) return false;
    if (m_hasUnsavedChanges) pushUndoState();

    nlohmann::json saveFile = performLoad(m_slots[slot].filePath);
    if (saveFile.empty()) { refreshSlots(); return false; }

    if (m_protectionEnabled) {
        if (!saveFile.contains("protectedData")) {
            m_slots[slot].metadata.state = SlotState::Corrupted;
            m_slots[slot].isOccupied = false;
            if (m_onTamperDetected) m_onTamperDetected("Slot " + std::to_string(slot) + " missing protectedData!");
            return false;
        }
        nlohmann::json userData;
        const std::string protectedStr = saveFile["protectedData"].is_string() ? saveFile["protectedData"].get<std::string>() : saveFile["protectedData"].dump();
        if (!verifyProtectedSaveData(protectedStr, userData)) {
            m_slots[slot].metadata.state = SlotState::Corrupted;
            m_slots[slot].isOccupied = false;
            if (m_onTamperDetected) m_onTamperDetected("Slot " + std::to_string(slot) + " corrupted/tampered!");
            return false;
        }
        m_data = userData;
    } else if (saveFile.contains("data")) {
        m_data = saveFile["data"];
    } else { m_data = saveFile; }

    if (saveFile.contains("metadata")) m_metadata = saveFile["metadata"];
    if (saveFile.contains("version") && saveFile["version"].get<int>() < m_currentVersion) {
        upgradeData(m_data, saveFile["version"].get<int>(), m_currentVersion);
    }

    m_currentSlot = slot;
    m_hasUnsavedChanges = false;
    m_slots[slot].isOccupied = true;
    m_slots[slot].metadata = getSlotMetadata(slot);
    if (m_onLoadComplete) m_onLoadComplete(true, m_slots[slot].filePath);
    return true;
}

bool SaveManager::deleteSlot(int slot) {
    if (slot < 0 || slot >= MAX_SLOTS) return false;
    if (fs::exists(m_slots[slot].filePath)) fs::remove(m_slots[slot].filePath);
    m_slots[slot].isOccupied = false;
    m_slots[slot].metadata = SaveMetadata();
    m_slots[slot].metadata.state = SlotState::Empty;
    if (m_currentSlot == slot) m_currentSlot = -1;
    if (m_onSlotUpdated) m_onSlotUpdated(slot, m_slots[slot].metadata);
    return true;
}

bool SaveManager::hasSlot(int slot) const { return slot >= 0 && slot < MAX_SLOTS && m_slots[slot].isOccupied; }
bool SaveManager::isSlotOccupied(int slot) const { return hasSlot(slot); }
bool SaveManager::isSlotCorrupted(int slot) const { return slot >= 0 && slot < MAX_SLOTS && m_slots[slot].metadata.state == SlotState::Corrupted; }
SlotState SaveManager::getSlotState(int slot) const { return (slot >= 0 && slot < MAX_SLOTS) ? m_slots[slot].metadata.state : SlotState::Empty; }

SaveMetadata SaveManager::getSlotMetadata(int slot) const {
    SaveMetadata metadata;
    std::string slotPath = getSlotPath(slot);
    if (!fs::exists(slotPath)) {
        metadata.state = SlotState::Empty;
        metadata.saveName = "Empty Slot " + std::to_string(slot);
        return metadata;
    }
    try {
        nlohmann::json data = const_cast<SaveManager*>(this)->performLoad(slotPath);
        if (data.empty()) { metadata.state = SlotState::Corrupted; return metadata; }

        metadata.saveName = data.value("slotName", "Slot " + std::to_string(slot));
        metadata.timestamp = data.value("timestamp", "");
        metadata.version = data.value("version", 1);
        metadata.playtimeSeconds = data.value("playtime", 0);
        metadata.playerLevel = data.value("playerLevel", 1);
        metadata.playerName = data.value("playerName", "");
        metadata.slotType = static_cast<SaveSlotType>(data.value("slotType", 2));
        metadata.saveCounter = data.value("saveCounter", 0);
        metadata.machineId = data.value("machineId", "");
        metadata.hashType = static_cast<HashType>(data.value("hashType", 0));
        if (data.contains("thumbnail")) metadata.thumbnail = data["thumbnail"].get<std::string>();
        metadata.fileSizeMB = static_cast<float>(fs::file_size(slotPath)) / (1024.f * 1024.f);

        if (m_protectionEnabled) {
            if (!data.contains("protectedData")) {
                metadata.state = SlotState::Corrupted;
            } else {
                nlohmann::json dummy;
                std::string protectedStr = data["protectedData"].is_string() ? data["protectedData"].get<std::string>() : data["protectedData"].dump();
                if (const_cast<SaveManager*>(this)->verifyProtectedSaveData(protectedStr, dummy)) {
                    metadata.state = SlotState::Occupied;
                } else { metadata.state = SlotState::Corrupted; }
            }
        } else { metadata.state = SlotState::Occupied; }
    } catch (...) { metadata.state = SlotState::Corrupted; }
    return metadata;
}

std::vector<SaveMetadata> SaveManager::listSaves() const { return listSavesWithMetadata(); }
std::vector<SaveMetadata> SaveManager::listSavesWithMetadata() const {
    std::vector<SaveMetadata> saves;
    for (int i = 0; i < MAX_SLOTS; i++) saves.push_back(getSlotMetadata(i));
    return saves;
}

int SaveManager::getFreeSlot() const {
    for (int i = 0; i < MAX_SLOTS; i++) if (!m_slots[i].isOccupied) return i;
    return -1;
}

int SaveManager::getLastSlot() const { return m_currentSlot; }

void SaveManager::quickSave() {
    int slot = getFreeSlot();
    if (slot < 0) {
        std::vector<std::pair<int, std::string>> slots;
        for (int i = 0; i < MAX_SLOTS; i++) {
            if (m_slots[i].isOccupied) slots.push_back({i, m_slots[i].metadata.timestamp});
        }
        if (!slots.empty()) {
            std::sort(slots.begin(), slots.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
            slot = slots[0].first;
        } else slot = 0;
    }
    saveSlot(slot, "Quick Save", SaveSlotType::Quick);
}

bool SaveManager::quickLoad() {
    int bestSlot = -1;
    std::string latestTime;
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (m_slots[i].isOccupied) {
            auto metadata = getSlotMetadata(i);
            if (metadata.slotType == SaveSlotType::Quick && metadata.timestamp > latestTime) {
                latestTime = metadata.timestamp; bestSlot = i;
            }
        }
    }
    if (bestSlot >= 0) return loadSlot(bestSlot);
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (m_slots[i].isOccupied) {
            auto metadata = getSlotMetadata(i);
            if (metadata.timestamp > latestTime) { latestTime = metadata.timestamp; bestSlot = i; }
        }
    }
    return (bestSlot >= 0) ? loadSlot(bestSlot) : false;
}

void SaveManager::autoSave() { saveSlot(0, "Auto Save", SaveSlotType::Auto); }
bool SaveManager::autoLoad() {
    for (int i = 0; i < MAX_SLOTS; i++) {
        if (m_slots[i].isOccupied && getSlotMetadata(i).slotType == SaveSlotType::Auto) return loadSlot(i);
    }
    return false;
}

// =========================================================
// SAUVEGARDE PRINCIPALE & ASYNC & DIFF
// =========================================================
bool SaveManager::save() { return saveAs(m_filePath); }
bool SaveManager::load() { return loadFrom(m_filePath); }

bool SaveManager::saveAs(const std::string& filePath) {
    if (m_isSaving) return false;
    if (m_protectionEnabled && m_hmacKey.empty()) {
        const char* err = "SaveManager: protection active sans cle HMAC, appelez setProtectionKeys()";
        std::cerr << err << std::endl;
        if (m_onError) m_onError(err);
        return false;
    }
    m_isSaving = true;
    nlohmann::json saveFile;
    saveFile["version"] = m_currentVersion;
    saveFile["timestamp"] = getTimestamp();
    saveFile["saveCounter"] = m_saveCounter;
    saveFile["machineId"] = m_machineId;
    saveFile["sessionId"] = m_sessionId;

    if (m_protectionEnabled) saveFile["protectedData"] = createProtectedSaveData(m_data);
    else saveFile["data"] = m_data;
    saveFile["metadata"] = m_metadata;

    bool result = performSave(filePath, saveFile);
    if (result) {
        m_hasUnsavedChanges = false;

        // M�j filetime pour le hot-reload
        if (m_hotReloadEnabled && fs::exists(filePath)) {
            m_lastFileModTime = fs::last_write_time(filePath);
        }

        if (m_onSaveComplete) m_onSaveComplete(true, filePath);
        pushUndoState();
    } else { if (m_onSaveComplete) m_onSaveComplete(false, filePath); }
    m_isSaving = false;
    return result;
}

bool SaveManager::loadFrom(const std::string& filePath) {
    if (m_isLoading) return false;
    m_isLoading = true;
    nlohmann::json saveFile = performLoad(filePath);
    if (saveFile.empty()) { m_isLoading = false; return false; }

    if (m_protectionEnabled) {
        if (!saveFile.contains("protectedData")) {
            m_isLoading = false;
            if (m_onTamperDetected) m_onTamperDetected("Save file missing protectedData!");
            return false;
        }
        nlohmann::json userData;
        const std::string protectedStr = saveFile["protectedData"].is_string() ? saveFile["protectedData"].get<std::string>() : saveFile["protectedData"].dump();
        if (!verifyProtectedSaveData(protectedStr, userData)) { m_isLoading = false; return false; }
        m_data = userData;
    } else if (saveFile.contains("data")) { m_data = saveFile["data"]; }
    else { m_data = saveFile; }

    if (saveFile.contains("metadata")) m_metadata = saveFile["metadata"];
    m_hasUnsavedChanges = false;

    // M�j filetime pour le hot-reload
    if (m_hotReloadEnabled && fs::exists(filePath)) {
        m_lastFileModTime = fs::last_write_time(filePath);
    }

    if (m_onLoadComplete) m_onLoadComplete(true, filePath);
    m_isLoading = false;
    return true;
}

bool SaveManager::saveWithProgress(std::function<void(float, const std::string&)> onProgress) {
    auto oldProgress = m_onProgress;
    m_onProgress = onProgress;
    bool res = save();
    m_onProgress = oldProgress;
    return res;
}

bool SaveManager::loadWithProgress(std::function<void(float, const std::string&)> onProgress) {
    auto oldProgress = m_onProgress;
    m_onProgress = onProgress;
    bool res = load();
    m_onProgress = oldProgress;
    return res;
}

std::future<bool> SaveManager::saveAsync() {
    m_cancelAsync = false;
    return std::async(std::launch::async, [this]() {
        if (m_cancelAsync) return false;
        return this->save();
    });
}

std::future<bool> SaveManager::loadAsync() {
    m_cancelAsync = false;
    return std::async(std::launch::async, [this]() {
        if (m_cancelAsync) return false;
        return this->load();
    });
}

void SaveManager::cancelAsync() { m_cancelAsync = true; }

void SaveManager::beginDiff() { m_diffData = m_data; }
void SaveManager::endDiff() { /* Utilis� pour sceller la diff c�t� client si n�cessaire */ }
bool SaveManager::saveDiff() {
    nlohmann::json patch = nlohmann::json::diff(m_diffData, m_data);
    return performSave(m_filePath + ".patch", patch);
}
bool SaveManager::applyDiff() {
    nlohmann::json patch = performLoad(m_filePath + ".patch");
    if (!patch.empty()) {
        m_data = m_data.patch(patch);
        m_hasUnsavedChanges = true;
        return true;
    }
    return false;
}
void SaveManager::clearDiff() { m_diffData.clear(); }

// =========================================================
// UPDATES ET TIMERS (AUTO-SAVE, DEBOUNCE, HOT-RELOAD)
// =========================================================
void SaveManager::update(float dt) {
    autoSaveCheck(dt);
    debouncedSaveCheck(dt);
    hotReloadCheck(dt);
}

void SaveManager::autoSaveCheck(float dt) {
    if (!m_autoSaveEnabled) return;
    m_autoSaveTimer += dt;
    if (m_autoSaveTimer >= m_autoSaveInterval && m_hasUnsavedChanges) {
        m_autoSaveTimer = 0.f; autoSave();
    }
}

void SaveManager::debouncedSaveCheck(float dt) {
    if (m_debouncePending) {
        m_debounceTimer += dt;
        if (m_debounceTimer >= m_debounceDelay) {
            save();
            m_debouncePending = false;
            m_debounceTimer = 0.f;
        }
    }
}

void SaveManager::hotReloadCheck(float dt) {
    if (!m_hotReloadEnabled) return;
    m_hotReloadTimer += dt;
    if (m_hotReloadTimer >= m_hotReloadInterval) {
        m_hotReloadTimer = 0.f;
        if (fs::exists(m_filePath)) {
            auto currentModTime = fs::last_write_time(m_filePath);
            if (currentModTime > m_lastFileModTime) {
                // Le fichier a �t� modifi� en externe
                if (load()) {
                    if (m_onHotReload) m_onHotReload();
                }
            }
        }
    }
}

void SaveManager::enableAutoSave(float intervalSeconds) { m_autoSaveEnabled = true; m_autoSaveInterval = intervalSeconds; }
void SaveManager::disableAutoSave() { m_autoSaveEnabled = false; }
void SaveManager::setAutoSaveOnSceneChange(bool enabled) { m_autoSaveOnSceneChange = enabled; }
void SaveManager::setAutoSaveOnDamage(bool enabled, float minDamage) { m_autoSaveOnDamage = enabled; m_minDamageForAutoSave = minDamage; }
void SaveManager::setAutoSaveOnLevelUp(bool enabled) { m_autoSaveOnLevelUp = enabled; }

void SaveManager::enableDebouncedSave(float delaySeconds) { m_debounceDelay = delaySeconds; }
void SaveManager::disableDebouncedSave() { m_debounceDelay = 0.f; m_debouncePending = false; }
void SaveManager::triggerDebouncedSave() { m_debouncePending = true; m_debounceTimer = 0.f; m_hasUnsavedChanges = true; }

void SaveManager::enableHotReloading(bool enable, float intervalSeconds) {
    m_hotReloadEnabled = enable;
    m_hotReloadInterval = intervalSeconds;
    if (enable && fs::exists(m_filePath)) {
        m_lastFileModTime = fs::last_write_time(m_filePath);
    }
}
void SaveManager::setOnHotReload(std::function<void()> callback) { m_onHotReload = callback; }


// =========================================================
// UNDO / REDO
// =========================================================
void SaveManager::pushUndoState() { saveUndoState(); }

void SaveManager::saveUndoState() {
    m_undoStack.push_back(m_data);
    if (m_undoStack.size() > MAX_UNDO_SIZE) m_undoStack.pop_front();
    m_redoStack.clear();
}

bool SaveManager::undo() {
    if (m_undoStack.empty()) return false;
    m_redoStack.push_back(m_data);
    m_data = m_undoStack.back();
    m_undoStack.pop_back();
    m_hasUnsavedChanges = true;
    return true;
}

bool SaveManager::redo() {
    if (m_redoStack.empty()) return false;
    m_undoStack.push_back(m_data);
    m_data = m_redoStack.back();
    m_redoStack.pop_back();
    m_hasUnsavedChanges = true;
    return true;
}

void SaveManager::clearUndoHistory() { m_undoStack.clear(); m_redoStack.clear(); }

// =========================================================
// CHUNKS
// =========================================================
void SaveManager::setChunksDirectory(const std::string& directory) { m_chunksDirectory = directory; fs::create_directories(m_chunksDirectory); }
bool SaveManager::saveChunk(const std::string& chunkId, const nlohmann::json& data) {
    ChunkData cd;
    cd.chunkId = chunkId; cd.data = data;
    cd.lastModified = std::chrono::system_clock::now();
    m_chunks[chunkId] = cd;
    return performSave(m_chunksDirectory + chunkId + ".chunk", data);
}
nlohmann::json SaveManager::loadChunk(const std::string& chunkId) {
    nlohmann::json j = performLoad(m_chunksDirectory + chunkId + ".chunk");
    if(!j.empty()) { m_chunks[chunkId] = {chunkId, j, "", "", std::chrono::system_clock::now(), 0, 0}; }
    return j;
}
bool SaveManager::hasChunk(const std::string& chunkId) const { return fs::exists(m_chunksDirectory + chunkId + ".chunk"); }
void SaveManager::deleteChunk(const std::string& chunkId) {
    if (hasChunk(chunkId)) fs::remove(m_chunksDirectory + chunkId + ".chunk");
    m_chunks.erase(chunkId);
}
void SaveManager::clearChunks() { m_chunks.clear(); for(auto& entry : fs::directory_iterator(m_chunksDirectory)) fs::remove(entry); }
void SaveManager::saveAllChunks() { for (const auto& [id, chunk] : m_chunks) saveChunk(id, chunk.data); }
void SaveManager::loadAllChunks() {
    for (const auto& entry : fs::directory_iterator(m_chunksDirectory)) {
        if (entry.path().extension() == ".chunk") loadChunk(entry.path().stem().string());
    }
}
std::vector<std::string> SaveManager::listChunks() const {
    std::vector<std::string> list;
    for (const auto& entry : fs::directory_iterator(m_chunksDirectory)) {
        if (entry.path().extension() == ".chunk") list.push_back(entry.path().stem().string());
    }
    return list;
}

// =========================================================
// INT�GRATION ENTIT�S / CAM�RA
// =========================================================
void SaveManager::saveEntities(EntityManager& entities, const std::string& key) {
    // Supposons que EntityManager a une m�thode serialize() qui retourne un json
    // m_data[key] = entities.serialize();
    m_hasUnsavedChanges = true;
}
void SaveManager::loadEntities(EntityManager& entities, const std::string& key) {
    // Supposons que EntityManager a une m�thode deserialize(json)
    // if(m_data.contains(key)) entities.deserialize(m_data[key]);
}
void SaveManager::saveCamera(Camera2D& camera) {
    // sf::Vector2f pos = camera.getPosition();
    // setVector2("camera_pos", pos);
}
void SaveManager::loadCamera(Camera2D& camera) {
    // sf::Vector2f pos = getVector2("camera_pos", {0,0});
    // camera.setPosition(pos);
}
void SaveManager::savePreferences(const std::string& filePath) { performSave(filePath, m_metadata); }
void SaveManager::loadPreferences(const std::string& filePath) { m_metadata = performLoad(filePath); }

// =========================================================
// VERSIONING & METADATA
// =========================================================
void SaveManager::onUpgrade(std::function<void(int, nlohmann::json&)> callback) { m_upgradeCallback = callback; }
bool SaveManager::upgradeData(nlohmann::json& data, int fromVersion, int toVersion) {
    if (!m_upgradeCallback) return false;
    for (int v = fromVersion; v < toVersion; v++) m_upgradeCallback(v, data);
    return true;
}

void SaveManager::setMetadata(const std::string& key, const nlohmann::json& value) { m_metadata[key] = value; }
nlohmann::json SaveManager::getMetadata(const std::string& key, const nlohmann::json& defaultValue) { return m_metadata.contains(key) ? m_metadata[key] : defaultValue; }
bool SaveManager::hasMetadata(const std::string& key) const { return m_metadata.contains(key); }
void SaveManager::setThumbnail(const std::string& base64Image) { m_metadata["thumbnail"] = base64Image; }
std::string SaveManager::getThumbnail() const { return m_metadata.contains("thumbnail") ? m_metadata["thumbnail"].get<std::string>() : ""; }
void SaveManager::setPlaytime(int seconds) { m_metadata["playtime"] = seconds; }
int SaveManager::getPlaytime() const { return m_metadata.contains("playtime") ? m_metadata["playtime"].get<int>() : 0; }
void SaveManager::incrementPlaytime(float dt) { setPlaytime(getPlaytime() + static_cast<int>(dt)); }

// =========================================================
// GETTERS / SETTERS (BASE & ARRAY/MAPS)
// =========================================================
void SaveManager::set(const std::string& key, const nlohmann::json& value) { m_data[key] = value; m_hasUnsavedChanges = true; }
nlohmann::json SaveManager::get(const std::string& key, const nlohmann::json& defaultValue) { return m_data.contains(key) ? m_data[key] : defaultValue; }
bool SaveManager::has(const std::string& key) const { return m_data.contains(key); }
void SaveManager::remove(const std::string& key) { m_data.erase(key); m_hasUnsavedChanges = true; }
void SaveManager::clear() { m_data.clear(); m_hasUnsavedChanges = true; }
bool SaveManager::isEmpty() const { return m_data.empty(); }

void SaveManager::setBool(const std::string& key, bool value) { set(key, value); }
bool SaveManager::getBool(const std::string& key, bool def) { return has(key) ? get(key).get<bool>() : def; }
void SaveManager::setInt(const std::string& key, int value) { set(key, value); }
int SaveManager::getInt(const std::string& key, int def) { return has(key) ? get(key).get<int>() : def; }
void SaveManager::setFloat(const std::string& key, float value) { set(key, value); }
float SaveManager::getFloat(const std::string& key, float def) { return has(key) ? get(key).get<float>() : def; }
void SaveManager::setDouble(const std::string& key, double value) { set(key, value); }
double SaveManager::getDouble(const std::string& key, double def) { return has(key) ? get(key).get<double>() : def; }
void SaveManager::setString(const std::string& key, const std::string& value) { set(key, value); }
std::string SaveManager::getString(const std::string& key, const std::string& def) { return has(key) ? get(key).get<std::string>() : def; }

void SaveManager::setVector2(const std::string& key, float x, float y) { nlohmann::json vec; vec["x"] = x; vec["y"] = y; set(key, vec); }
void SaveManager::setVector2(const std::string& key, const sf::Vector2f& vec) { setVector2(key, vec.x, vec.y); }
sf::Vector2f SaveManager::getVector2(const std::string& key, const sf::Vector2f& def) {
    if (has(key)) { auto vec = get(key); return {vec["x"].get<float>(), vec["y"].get<float>()}; } return def;
}
void SaveManager::setColor(const std::string& key, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    nlohmann::json color; color["r"] = r; color["g"] = g; color["b"] = b; color["a"] = a; set(key, color);
}
void SaveManager::setColor(const std::string& key, const sf::Color& color) { setColor(key, color.r, color.g, color.b, color.a); }
sf::Color SaveManager::getColor(const std::string& key, const sf::Color& def) {
    if (has(key)) { auto color = get(key); return sf::Color(color["r"].get<uint8_t>(), color["g"].get<uint8_t>(), color["b"].get<uint8_t>(), color["a"].get<uint8_t>()); } return def;
}

void SaveManager::setArray(const std::string& key, const std::vector<std::string>& values) { set(key, values); }
std::vector<std::string> SaveManager::getArray(const std::string& key) const { return has(key) ? m_data[key].get<std::vector<std::string>>() : std::vector<std::string>(); }
void SaveManager::setIntArray(const std::string& key, const std::vector<int>& values) { set(key, values); }
std::vector<int> SaveManager::getIntArray(const std::string& key) const { return has(key) ? m_data[key].get<std::vector<int>>() : std::vector<int>(); }
void SaveManager::setFloatArray(const std::string& key, const std::vector<float>& values) { set(key, values); }
std::vector<float> SaveManager::getFloatArray(const std::string& key) const { return has(key) ? m_data[key].get<std::vector<float>>() : std::vector<float>(); }
void SaveManager::setVector2Array(const std::string& key, const std::vector<sf::Vector2f>& values) {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& v : values) arr.push_back({{"x", v.x}, {"y", v.y}});
    set(key, arr);
}
std::vector<sf::Vector2f> SaveManager::getVector2Array(const std::string& key) const {
    std::vector<sf::Vector2f> res;
    if (has(key) && m_data[key].is_array()) {
        for(const auto& v : m_data[key]) res.push_back({v["x"].get<float>(), v["y"].get<float>()});
    }
    return res;
}
void SaveManager::setBoolArray(const std::string& key, const std::vector<bool>& values) { set(key, values); }
std::vector<bool> SaveManager::getBoolArray(const std::string& key) const { return has(key) ? m_data[key].get<std::vector<bool>>() : std::vector<bool>(); }

void SaveManager::setMap(const std::string& key, const std::unordered_map<std::string, int>& values) { set(key, values); }
std::unordered_map<std::string, int> SaveManager::getMap(const std::string& key) const { return has(key) ? m_data[key].get<std::unordered_map<std::string, int>>() : std::unordered_map<std::string, int>(); }
void SaveManager::setStringMap(const std::string& key, const std::unordered_map<std::string, std::string>& values) { set(key, values); }
std::unordered_map<std::string, std::string> SaveManager::getStringMap(const std::string& key) const { return has(key) ? m_data[key].get<std::unordered_map<std::string, std::string>>() : std::unordered_map<std::string, std::string>(); }
void SaveManager::setFloatMap(const std::string& key, const std::unordered_map<std::string, float>& values) { set(key, values); }
std::unordered_map<std::string, float> SaveManager::getFloatMap(const std::string& key) const { return has(key) ? m_data[key].get<std::unordered_map<std::string, float>>() : std::unordered_map<std::string, float>(); }
void SaveManager::setObject(const std::string& key, const nlohmann::json& object) { set(key, object); }
nlohmann::json SaveManager::getObject(const std::string& key) const { return has(key) ? m_data[key] : nlohmann::json::object(); }

// =========================================================
// PROTECTION DES CLES
// =========================================================
void SaveManager::protectKey(const std::string& key) { if (std::find(m_protectedKeys.begin(), m_protectedKeys.end(), key) == m_protectedKeys.end()) m_protectedKeys.push_back(key); }
void SaveManager::unprotectKey(const std::string& key) { m_protectedKeys.erase(std::remove(m_protectedKeys.begin(), m_protectedKeys.end(), key), m_protectedKeys.end()); }
bool SaveManager::isProtected(const std::string& key) const { return std::find(m_protectedKeys.begin(), m_protectedKeys.end(), key) != m_protectedKeys.end(); }
void SaveManager::setReadOnly(const std::string& key, bool readOnly) {
    if (readOnly) { if (!isReadOnly(key)) m_readOnlyKeys.push_back(key); }
    else m_readOnlyKeys.erase(std::remove(m_readOnlyKeys.begin(), m_readOnlyKeys.end(), key), m_readOnlyKeys.end());
}
bool SaveManager::isReadOnly(const std::string& key) const { return std::find(m_readOnlyKeys.begin(), m_readOnlyKeys.end(), key) != m_readOnlyKeys.end(); }
void SaveManager::setAllowPlayerModify(bool allow) { m_allowPlayerModify = allow; }
bool SaveManager::getAllowPlayerModify() const { return m_allowPlayerModify; }
bool SaveManager::setIfAllowed(const std::string& key, const nlohmann::json& value) {
    if (isProtected(key) && !m_allowPlayerModify) { if (m_onError) m_onError("Cannot modify protected key"); return false; }
    if (isReadOnly(key)) { if (m_onError) m_onError("Cannot modify read-only key"); return false; }
    set(key, value); return true;
}

// =========================================================
// VALIDATION & REPAIR
// =========================================================
bool SaveManager::verifyIntegrity() { return !detectTampering(m_filePath); }
bool SaveManager::validate() const { return !m_data.empty(); }
void SaveManager::repair() { if(!verifyIntegrity()) { clear(); m_hasUnsavedChanges = true; } }
std::string SaveManager::getFileChecksum() { return computeHashSHA256(m_data.dump()); }
bool SaveManager::verifySlotIntegrity(int slot) { return getSlotMetadata(slot).state != SlotState::Corrupted; }

// =========================================================
// BACKUP
// =========================================================
bool SaveManager::createBackup() { return createBackupFile(m_filePath); }
bool SaveManager::createBackupFile(const std::string& filePath) {
    if (!fs::exists(filePath)) return false;
    std::string backupPath = m_backupDirectory + fs::path(filePath).stem().string() + "_" + getTimestamp() + ".backup";
    std::replace(backupPath.begin(), backupPath.end(), ':', '-'); std::replace(backupPath.begin(), backupPath.end(), ' ', '_');
    try {
        fs::copy_file(filePath, backupPath, fs::copy_options::overwrite_existing);
        std::vector<fs::path> backups;
        for (const auto& entry : fs::directory_iterator(m_backupDirectory)) if (entry.path().extension() == ".backup") backups.push_back(entry.path());
        std::sort(backups.begin(), backups.end(), std::greater<fs::path>());
        while (backups.size() > static_cast<size_t>(m_maxAutoBackups)) { fs::remove(backups.back()); backups.pop_back(); }
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(std::string("Backup failed: ") + e.what());
        return false;
    }
}
bool SaveManager::restoreBackup() { return restoreBackupFile(m_filePath); }
bool SaveManager::restoreBackupFile(const std::string& filePath) {
    try {
        std::vector<fs::path> backups;
        for (const auto& entry : fs::directory_iterator(m_backupDirectory)) {
            if (entry.path().extension() == ".backup") backups.push_back(entry.path());
        }
        if (backups.empty()) return false;
        std::sort(backups.begin(), backups.end(), std::greater<fs::path>());
        fs::copy_file(backups.front(), filePath, fs::copy_options::overwrite_existing);
        return true;
    } catch (const std::exception& e) {
        if (m_onError) m_onError(std::string("Backup restore failed: ") + e.what());
        return false;
    }
}
bool SaveManager::hasBackup() const {
    for (const auto& entry : fs::directory_iterator(m_backupDirectory)) {
        if (entry.path().extension() == ".backup") {
            return true;
        }
    }
    return false;
}

// =========================================================
// IMPORT / EXPORT
// =========================================================
std::string SaveManager::exportToJson(bool pretty) const { return m_data.dump(pretty ? 4 : -1); }
std::string SaveManager::exportToIni() const {
    CSimpleIniA ini; ini.SetUnicode();
    for (auto& [key, val] : m_data.items()) {
        if(val.is_number()) ini.SetDoubleValue("SaveData", key.c_str(), val.get<double>());
        else if(val.is_boolean()) ini.SetBoolValue("SaveData", key.c_str(), val.get<bool>());
        else ini.SetValue("SaveData", key.c_str(), val.is_string() ? val.get<std::string>().c_str() : val.dump().c_str());
    }
    std::string output; ini.Save(output); return output;
}
std::vector<uint8_t> SaveManager::exportToBinary() const { return nlohmann::json::to_msgpack(m_data); }
std::string SaveManager::exportToEncrypted() const { return const_cast<SaveManager*>(this)->encryptAES(m_data.dump(), m_encryptionKey); }

bool SaveManager::importFromJson(const std::string& json) { try { m_data = nlohmann::json::parse(json); return true; } catch(...) { return false; } }
bool SaveManager::importFromIni(const std::string& iniData) {
    CSimpleIniA ini; ini.SetUnicode();
    if(ini.LoadData(iniData) < 0) return false;
    CSimpleIniA::TNamesDepend keys; ini.GetAllKeys("SaveData", keys);
    for(const auto& key : keys) setString(key.pItem, ini.GetValue("SaveData", key.pItem));
    return true;
}
bool SaveManager::importFromBinary(const std::vector<uint8_t>& data) { try { m_data = nlohmann::json::from_msgpack(data); return true; } catch(...) { return false; } }
bool SaveManager::importFromEncrypted(const std::string& encrypted) { return importFromJson(decryptAES(encrypted, m_encryptionKey)); }

bool SaveManager::exportToFile(const std::string& path, ExportFormat format) {
    std::ofstream file(path, std::ios::binary); if(!file.is_open()) return false;
    if(format == ExportFormat::JSON) { std::string s = exportToJson(); file.write(s.c_str(), s.size()); }
    else if(format == ExportFormat::INI) { std::string s = exportToIni(); file.write(s.c_str(), s.size()); }
    else if(format == ExportFormat::Binary) { auto v = exportToBinary(); file.write((char*)v.data(), v.size()); }
    else { std::string s = exportToEncrypted(); file.write(s.c_str(), s.size()); }
    return true;
}
bool SaveManager::importFromFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary); if(!file.is_open()) return false;
    std::string s((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if(s.empty()) return false;
    if(s[0] == '{') return importFromJson(s); // Devine JSON
    else if(s.find("[SaveData]") != std::string::npos) return importFromIni(s); // Devine INI
    return importFromEncrypted(s); // Fallback
}
bool SaveManager::exportSlot(int slot, const std::string& path, ExportFormat format) {
    if(!loadSlot(slot)) return false;
    return exportToFile(path, format);
}
bool SaveManager::importToSlot(int slot, const std::string& path) {
    if(importFromFile(path)) return saveSlot(slot);
    return false;
}

// =========================================================
// CLOUD (Mock implementation - requires specific HTTP lib)
// =========================================================
bool SaveManager::uploadToCloud(const std::string& url, const std::string& token) {
    std::cerr << "Cloud upload not implemented (Requires external library like cURL)" << std::endl;
    return false;
}
bool SaveManager::downloadFromCloud(const std::string& url, const std::string& token) {
    std::cerr << "Cloud download not implemented" << std::endl;
    return false;
}

// =========================================================
// UI (Placeholders)
// =========================================================
void SaveManager::showSaveUI() { std::cout << "Displaying Save UI..." << std::endl; }
void SaveManager::showLoadUI() { std::cout << "Displaying Load UI..." << std::endl; }

// =========================================================
// CALLBACKS
// =========================================================
void SaveManager::setOnSaveComplete(std::function<void(bool, const std::string&)> cb) { m_onSaveComplete = cb; }
void SaveManager::setOnLoadComplete(std::function<void(bool, const std::string&)> cb) { m_onLoadComplete = cb; }
void SaveManager::setOnProgress(std::function<void(float, const std::string&)> cb) { m_onProgress = cb; }
void SaveManager::setOnError(std::function<void(const std::string&)> cb) { m_onError = cb; }
void SaveManager::setOnSlotUpdated(std::function<void(int, const SaveMetadata&)> cb) { m_onSlotUpdated = cb; }

// =========================================================
// UTILITAIRES DEBUG
// =========================================================
size_t SaveManager::getSize() const { return m_data.dump().size(); }
size_t SaveManager::getRawSize() const { return fs::exists(m_filePath) ? fs::file_size(m_filePath) : 0; }

void SaveManager::printContents() const {
    std::cout << "\n=== SaveManager ===" << std::endl;
    std::cout << "Current Slot: " << m_currentSlot << std::endl;
    std::cout << "Modified: " << (m_hasUnsavedChanges ? "Yes" : "No") << std::endl;
    std::cout << "Protection: " << (m_protectionEnabled ? "Enabled" : "Disabled") << std::endl;
    std::cout << "Slots:" << std::endl;
    for (int i = 0; i < MAX_SLOTS; i++) {
        std::cout << "  Slot " << i << ": ";
        if (m_slots[i].isOccupied) {
            std::cout << m_slots[i].metadata.saveName;
            if (m_slots[i].metadata.state == SlotState::Corrupted) std::cout << " [CORRUPTED]";
        } else { std::cout << "Empty"; }
        std::cout << std::endl;
    }
    std::cout << "===================" << std::endl;
}

} // namespace win
