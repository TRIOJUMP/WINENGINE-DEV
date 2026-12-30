// win/Network/NetworkTypes.hpp
#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <cstring>
#include <chrono>
#include <limits>
#include <nlohmann/json.hpp>

namespace win {
namespace Network {

// =========================================================
// CONSTANTES
// =========================================================
constexpr int MAX_PLAYERS = 8;
constexpr int MAX_INPUT_SIZE = 32;
constexpr int ROLLBACK_FRAMES = 5;
constexpr int PREDICTION_FRAMES = 3;
constexpr int INPUT_DELAY_FRAMES = 2;

// =========================================================
// TYPES DE BASE
// =========================================================
using FrameNumber = uint32_t;
using InputHash = uint32_t;
using PlayerId = uint8_t;

// =========================================================
// STRUCTURE DES INPUTS POUR GGPO
// =========================================================
struct GameInput {
    FrameNumber frame = 0;
    uint32_t buttons = 0;
    float leftStickX = 0.f;
    float leftStickY = 0.f;
    float rightStickX = 0.f;
    float rightStickY = 0.f;
    uint8_t playerId = 0;
    InputHash hash = 0;

    bool operator==(const GameInput& other) const {
        return frame == other.frame && buttons == other.buttons &&
               leftStickX == other.leftStickX && leftStickY == other.leftStickY &&
               rightStickX == other.rightStickX && rightStickY == other.rightStickY &&
               playerId == other.playerId;
    }

    bool operator!=(const GameInput& other) const {
        return !(*this == other);
    }

    std::vector<uint8_t> serialize() const {
        std::vector<uint8_t> data(sizeof(GameInput));
        std::memcpy(data.data(), this, sizeof(GameInput));
        return data;
    }

    static GameInput deserialize(const uint8_t* data, size_t size) {
        GameInput input;
        if (size >= sizeof(GameInput)) {
            std::memcpy(&input, data, sizeof(GameInput));
        }
        return input;
    }

    static GameInput deserialize(const std::vector<uint8_t>& data) {
        return deserialize(data.data(), data.size());
    }

    InputHash calculateHash() const {
        uint32_t h = frame;
        h ^= buttons << 1;
        h ^= static_cast<uint32_t>(leftStickX * 1000) << 2;
        h ^= static_cast<uint32_t>(leftStickY * 1000) << 3;
        h ^= static_cast<uint32_t>(rightStickX * 1000) << 4;
        h ^= static_cast<uint32_t>(rightStickY * 1000) << 5;
        h ^= playerId << 6;
        return h;
    }
};

// =========================================================
// CONFIGURATION EOS (sans forward declaration)
// =========================================================
struct EOSConfig {
    std::string productId;
    std::string sandboxId;
    std::string deploymentId;
    std::string clientId;
    std::string clientSecret;
    int maxPlayers = 4;
    int port = 7777;
};

// =========================================================
// STRUCTURE DE SALON (LOBBY)
// =========================================================
struct GameLobby {
    std::string lobbyId;
    std::string name;
    std::string ownerId;
    std::vector<std::string> playerIds;
    int maxPlayers = 4;
    int currentPlayers = 1;
    bool hasPassword = false;
    std::string bucketId;
    int level = 1;

    std::string toJson() const {
        return nlohmann::json{
            {"lobbyId", lobbyId},
            {"name", name},
            {"ownerId", ownerId},
            {"maxPlayers", maxPlayers},
            {"currentPlayers", currentPlayers}
        }.dump();
    }

    static GameLobby fromJson(const std::string& json) {
        GameLobby lobby;
        const auto parsed = nlohmann::json::parse(json, nullptr, false);
        if (!parsed.is_object()) return lobby;
        auto readString = [&](const char* key, std::string& value) {
            const auto it = parsed.find(key);
            if (it != parsed.end() && it->is_string()) value = it->get<std::string>();
        };
        auto readInt = [&](const char* key, int& value) {
            const auto it = parsed.find(key);
            if (it == parsed.end() || !it->is_number_integer()) return;
            if (it->is_number_unsigned()) {
                const uint64_t parsedValue = it->get<uint64_t>();
                if (parsedValue <= static_cast<uint64_t>(std::numeric_limits<int>::max())) {
                    value = static_cast<int>(parsedValue);
                }
            } else {
                const int64_t parsedValue = it->get<int64_t>();
                if (parsedValue >= std::numeric_limits<int>::min() &&
                    parsedValue <= std::numeric_limits<int>::max()) {
                    value = static_cast<int>(parsedValue);
                }
            }
        };
        readString("lobbyId", lobby.lobbyId);
        readString("name", lobby.name);
        readString("ownerId", lobby.ownerId);
        readInt("maxPlayers", lobby.maxPlayers);
        readInt("currentPlayers", lobby.currentPlayers);
        return lobby;
    }
};

// =========================================================
// ÉVÉNEMENTS RÉSEAU
// =========================================================
enum class NetEventType {
    None,
    Connected,
    Disconnected,
    LobbyCreated,
    LobbyJoined,
    LobbyLeft,
    PlayerJoined,
    PlayerLeft,
    GameStarted,
    GameEnded,
    InputReceived,
    RollbackOccurred,
    DesyncDetected,
    SyncComplete,
    Error
};

struct NetEvent {
    NetEventType type = NetEventType::None;
    std::string data;
    int playerId = -1;
    FrameNumber frame = 0;
    float timestamp = 0.f;
};

} // namespace Network
} // namespace win