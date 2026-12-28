// win/Network/EOSManager.hpp
#pragma once
#include "NetworkTypes.hpp"

// Inclusion directe des headers EOS
#include <eos_sdk.h>
#include <eos_common.h>
#include <eos_connect.h>
#include <eos_lobby.h>
#include <eos_p2p.h>
#include <string>
#include <unordered_map>
#include <functional>
#include <memory>
#include <vector>

namespace win {
namespace Network {

// =========================================================
// EOS MANAGER
// =========================================================
class EOSManager {
private:
    // Instance EOS
    EOS_HPlatform m_platformHandle = nullptr;
    bool m_initialized = false;

    // Identifiants (type réel d'EOS)
    ::EOS_ProductUserId m_localUserId = nullptr;
    std::string m_localUserIdString;

    // Interfaces
    EOS_HConnect m_connectInterface = nullptr;
    EOS_HLobby m_lobbyInterface = nullptr;
    EOS_HP2P m_p2pInterface = nullptr;

    // Salon courant
    std::string m_currentLobbyId;
    std::vector<::EOS_ProductUserId> m_lobbyMembers;

    // Callbacks
    std::function<void(const std::string&, int)> m_onLobbyCreated;
    std::function<void(const std::string&)> m_onLobbyJoined;
    std::function<void()> m_onLobbyLeft;
    std::function<void(int, const std::string&)> m_onPlayerJoined;
    std::function<void(int, const std::string&)> m_onPlayerLeft;
    std::function<void(const std::vector<uint8_t>&, const std::string&)> m_onDataReceived;
    std::function<void(const std::string&)> m_onError;

    // Méthodes internes
    void initializeInterfaces();
    void shutdownInterfaces();
    static std::string productUserIdToString(::EOS_ProductUserId userId);
    static ::EOS_ProductUserId stringToProductUserId(const std::string& str);

public:
    EOSManager();
    ~EOSManager();

    // =========================================================
    // INITIALISATION
    // =========================================================
    bool init(const std::string& productId, const std::string& sandboxId,
              const std::string& deploymentId, const std::string& clientId,
              const std::string& clientSecret);
    void shutdown();
    void tick();
    bool isInitialized() const { return m_initialized; }

    // =========================================================
    // AUTHENTIFICATION
    // =========================================================
    void login(const std::string& username);
    void logout();
    bool isLoggedIn() const { return m_localUserId != nullptr; }
    std::string getLocalUserId() const { return m_localUserIdString; }

    // =========================================================
    // LOBBY (SALONS)
    // =========================================================
    void createLobby(const std::string& name, int maxPlayers = 4, bool isPrivate = false);
    void joinLobby(const std::string& lobbyId);
    void leaveLobby();
    void sendLobbyMessage(const std::vector<uint8_t>& data);

    std::string getCurrentLobbyId() const { return m_currentLobbyId; }
    int getLobbyMemberCount() const { return static_cast<int>(m_lobbyMembers.size()); }

    // =========================================================
    // P2P
    // =========================================================
    bool openP2PSocket(uint16_t port = 7777);
    void closeP2PSocket();
    void sendToPeer(const std::string& targetUserId, const std::vector<uint8_t>& data);
    void sendToAll(const std::vector<uint8_t>& data);

    // =========================================================
    // CALLBACKS
    // =========================================================
    void onLobbyCreated(std::function<void(const std::string&, int)> cb) { m_onLobbyCreated = cb; }
    void onLobbyJoined(std::function<void(const std::string&)> cb) { m_onLobbyJoined = cb; }
    void onLobbyLeft(std::function<void()> cb) { m_onLobbyLeft = cb; }
    void onPlayerJoined(std::function<void(int, const std::string&)> cb) { m_onPlayerJoined = cb; }
    void onPlayerLeft(std::function<void(int, const std::string&)> cb) { m_onPlayerLeft = cb; }
    void onDataReceived(std::function<void(const std::vector<uint8_t>&, const std::string&)> cb) {
        m_onDataReceived = cb;
    }
    void onError(std::function<void(const std::string&)> cb) { m_onError = cb; }
};

} // namespace Network
} // namespace win
