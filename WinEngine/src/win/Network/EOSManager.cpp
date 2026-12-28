// win/Network/EOSManager.cpp
#include <win/Network/EOSManager.hpp>
#include <win/Utils/Logger.hpp>
#include <cstring>

namespace win {
namespace Network {

// =========================================================
// CONVERSION UTILITIES
// =========================================================
std::string EOSManager::productUserIdToString(::EOS_ProductUserId userId) {
    if (!userId) return "";
    char buffer[EOS_PRODUCTUSERID_MAX_LENGTH + 1];
    int32_t len = EOS_PRODUCTUSERID_MAX_LENGTH;
    if (EOS_ProductUserId_ToString(userId, buffer, &len) == EOS_EResult::EOS_Success) {
        return std::string(buffer);
    }
    return "";
}

::EOS_ProductUserId EOSManager::stringToProductUserId(const std::string& str) {
    if (str.empty()) return nullptr;
    return EOS_ProductUserId_FromString(str.c_str());
}

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR
// =========================================================
EOSManager::EOSManager() = default;
EOSManager::~EOSManager() {
    shutdown();
}

// =========================================================
// INITIALISATION
// =========================================================
bool EOSManager::init(const std::string& productId, const std::string& sandboxId,
                       const std::string& deploymentId, const std::string& clientId,
                       const std::string& clientSecret) {
    if (m_initialized) return true;

    // Initialiser le SDK EOS
    EOS_InitializeOptions initOptions;
    memset(&initOptions, 0, sizeof(initOptions));
    initOptions.ApiVersion = EOS_INITIALIZE_API_LATEST;
    initOptions.ProductName = "WinEngine";
    initOptions.ProductVersion = "1.0.0";
    initOptions.AllocateMemoryFunction = nullptr;
    initOptions.OverrideThreadAffinity = nullptr;

    EOS_EResult result = EOS_Initialize(&initOptions);
    if (result != EOS_EResult::EOS_Success) {
        WIN_LOG_ERROR("EOS_Initialize failed: " + std::to_string(static_cast<int>(result)));
        return false;
    }

    // Créer la plateforme
    EOS_Platform_Options platformOptions;
    memset(&platformOptions, 0, sizeof(platformOptions));
    platformOptions.ApiVersion = EOS_PLATFORM_OPTIONS_API_LATEST;
    platformOptions.ProductId = productId.c_str();
    platformOptions.SandboxId = sandboxId.c_str();
    platformOptions.DeploymentId = deploymentId.c_str();
    platformOptions.ClientCredentials.ClientId = clientId.c_str();
    platformOptions.ClientCredentials.ClientSecret = clientSecret.c_str();
    platformOptions.bIsServer = false;

    m_platformHandle = EOS_Platform_Create(&platformOptions);
    if (!m_platformHandle) {
        WIN_LOG_ERROR("EOS_Platform_Create failed");
        EOS_Shutdown();
        return false;
    }

    initializeInterfaces();
    m_initialized = true;
    WIN_LOG_INFO("EOS initialized successfully");
    return true;
}

void EOSManager::initializeInterfaces() {
    if (m_platformHandle) {
        m_connectInterface = EOS_Platform_GetConnectInterface(m_platformHandle);
        m_lobbyInterface = EOS_Platform_GetLobbyInterface(m_platformHandle);
        m_p2pInterface = EOS_Platform_GetP2PInterface(m_platformHandle);
    }
}

void EOSManager::shutdownInterfaces() {
    m_connectInterface = nullptr;
    m_lobbyInterface = nullptr;
    m_p2pInterface = nullptr;
}

void EOSManager::shutdown() {
    if (!m_initialized) return;

    leaveLobby();
    closeP2PSocket();
    shutdownInterfaces();

    if (m_platformHandle) {
        EOS_Platform_Release(m_platformHandle);
        m_platformHandle = nullptr;
    }

    EOS_Shutdown();
    m_initialized = false;
    WIN_LOG_INFO("EOS shutdown");
}

void EOSManager::tick() {
    if (m_platformHandle) {
        EOS_Platform_Tick(m_platformHandle);
    }
}

// =========================================================
// AUTHENTIFICATION
// =========================================================
void EOSManager::login(const std::string& username) {
    if (!m_initialized) {
        if (m_onError) m_onError("EOS not initialized");
        return;
    }

    WIN_LOG_INFO("Login requested for: " + username);
    m_localUserIdString = username;
}

void EOSManager::logout() {
    m_localUserId = nullptr;
    m_localUserIdString.clear();
    WIN_LOG_INFO("Logged out");
}

// =========================================================
// LOBBY
// =========================================================
void EOSManager::createLobby(const std::string& name, int maxPlayers, bool isPrivate) {
    if (!m_initialized) {
        if (m_onError) m_onError("EOS not initialized");
        return;
    }

    WIN_LOG_INFO("Creating lobby: " + name + " (max=" + std::to_string(maxPlayers) +
                 ", private=" + (isPrivate ? "true" : "false") + ")");

    m_currentLobbyId = "lobby_" + name;
    if (m_onLobbyCreated) {
        m_onLobbyCreated(m_currentLobbyId, maxPlayers);
    }
}

void EOSManager::joinLobby(const std::string& lobbyId) {
    if (!m_initialized) {
        if (m_onError) m_onError("EOS not initialized");
        return;
    }

    WIN_LOG_INFO("Joining lobby: " + lobbyId);
    m_currentLobbyId = lobbyId;

    if (m_onLobbyJoined) {
        m_onLobbyJoined(lobbyId);
    }
}

void EOSManager::leaveLobby() {
    if (m_currentLobbyId.empty()) return;

    WIN_LOG_INFO("Leaving lobby: " + m_currentLobbyId);
    m_currentLobbyId.clear();
    m_lobbyMembers.clear();

    if (m_onLobbyLeft) {
        m_onLobbyLeft();
    }
}

void EOSManager::sendLobbyMessage(const std::vector<uint8_t>& data) {
    if (m_currentLobbyId.empty()) {
        if (m_onError) m_onError("Not in a lobby");
        return;
    }

    sendToAll(data);
}

// =========================================================
// P2P
// =========================================================
bool EOSManager::openP2PSocket(uint16_t port) {
    if (!m_p2pInterface) {
        if (m_onError) m_onError("P2P interface not available");
        return false;
    }

    WIN_LOG_INFO("Opening P2P socket on port " + std::to_string(port));

    // Configurer le port P2P
    EOS_P2P_SetPortRangeOptions portOptions;
    memset(&portOptions, 0, sizeof(portOptions));
    portOptions.ApiVersion = EOS_P2P_SETPORTRANGE_API_LATEST;
    portOptions.Port = port;
    portOptions.MaxAdditionalPortsToTry = 99;
    EOS_P2P_SetPortRange(m_p2pInterface, &portOptions);

    // Configurer le contrôle des relais
    EOS_P2P_SetRelayControlOptions relayOptions;
    memset(&relayOptions, 0, sizeof(relayOptions));
    relayOptions.ApiVersion = EOS_P2P_SETRELAYCONTROL_API_LATEST;
    relayOptions.RelayControl = EOS_ERelayControl::EOS_RC_AllowRelays;
    EOS_P2P_SetRelayControl(m_p2pInterface, &relayOptions);

    return true;
}

void EOSManager::closeP2PSocket() {
    WIN_LOG_INFO("Closing P2P socket");

    if (m_p2pInterface && m_localUserId) {
        EOS_P2P_CloseConnectionsOptions closeOptions;
        memset(&closeOptions, 0, sizeof(closeOptions));
        closeOptions.ApiVersion = EOS_P2P_CLOSECONNECTIONS_API_LATEST;
        closeOptions.LocalUserId = m_localUserId;
        closeOptions.SocketId = nullptr;
        EOS_P2P_CloseConnections(m_p2pInterface, &closeOptions);
    }
}

void EOSManager::sendToPeer(const std::string& targetUserId, const std::vector<uint8_t>& data) {
    if (!m_p2pInterface || !m_localUserId) {
        if (m_onError) m_onError("P2P not ready");
        return;
    }

    ::EOS_ProductUserId target = stringToProductUserId(targetUserId);
    if (!target) {
        if (m_onError) m_onError("Invalid target user ID: " + targetUserId);
        return;
    }

    // Créer un Socket ID
    EOS_P2P_SocketId socketId;
    memset(&socketId, 0, sizeof(socketId));
    socketId.ApiVersion = EOS_P2P_SOCKETID_API_LATEST;
    strncpy(socketId.SocketName, "WinEngineP2P", sizeof(socketId.SocketName) - 1);

    // Envoyer le packet
    EOS_P2P_SendPacketOptions options;
    memset(&options, 0, sizeof(options));
    options.ApiVersion = EOS_P2P_SENDPACKET_API_LATEST;
    options.LocalUserId = m_localUserId;
    options.RemoteUserId = target;
    options.SocketId = &socketId;
    options.Channel = 0;
    options.DataLengthBytes = static_cast<uint32_t>(data.size());
    options.Data = data.data();
    options.bAllowDelayedDelivery = EOS_TRUE;
    options.Reliability = EOS_EPacketReliability::EOS_PR_ReliableOrdered;
    options.bDisableAutoAcceptConnection = EOS_FALSE;

    EOS_EResult result = EOS_P2P_SendPacket(m_p2pInterface, &options);
    if (result != EOS_EResult::EOS_Success) {
        WIN_LOG_WARNING("EOS_P2P_SendPacket failed: " + std::to_string(static_cast<int>(result)));
    } else {
        WIN_LOG_DEBUG("Sent " + std::to_string(data.size()) + " bytes to " + targetUserId);
    }
}

void EOSManager::sendToAll(const std::vector<uint8_t>& data) {
    for (const auto& member : m_lobbyMembers) {
        std::string memberId = productUserIdToString(member);
        if (!memberId.empty() && memberId != m_localUserIdString) {
            sendToPeer(memberId, data);
        }
    }
}

} // namespace Network
} // namespace win
