// win/Network/PeerToPeerLocal.cpp
#include <win/Network/PeerToPeerLocal.hpp>
#include <win/Utils/Logger.hpp>
#include <thread>
#include <chrono>
#include <cstring>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

namespace win {
namespace Network {

namespace {
std::string hmacSha256(const std::string& key, const std::string& data) {
    unsigned char out[EVP_MAX_MD_SIZE];
    unsigned int len = 0;
    HMAC(EVP_sha256(), key.data(), static_cast<int>(key.size()),
         reinterpret_cast<const unsigned char*>(data.data()), data.size(), out, &len);
    return std::string(reinterpret_cast<const char*>(out), len);
}
} // namespace

// =========================================================
// CONVERSION IP (uniquement SFML)
// =========================================================
std::optional<sf::IpAddress> PeerToPeerLocal::stringToIp(const std::string& ipStr) {
    if (ipStr.empty()) {
        return std::nullopt;
    }
    if (ipStr == "localhost") {
        return sf::IpAddress::LocalHost;
    }
    if (ipStr == "broadcast") {
        return sf::IpAddress::Broadcast;
    }

    auto resolved = sf::IpAddress::resolve(ipStr);
    if (resolved.has_value()) {
        return resolved.value();
    }

    return std::nullopt;
}

// =========================================================
// CONSTRUCTEUR / DESTRUCTEUR
// =========================================================
PeerToPeerLocal::PeerToPeerLocal()
    : m_lastHeartbeat(std::chrono::steady_clock::now()) {
    m_socket.setBlocking(false);
}

PeerToPeerLocal::~PeerToPeerLocal() {
    stop();
}

// =========================================================
// THREAD DE RÉCEPTION
// =========================================================
void PeerToPeerLocal::receiveLoop() {
    while (m_running) {
        sf::Packet packet;
        std::optional<sf::IpAddress> sender;
        unsigned short port = 0;

        sf::Socket::Status status = m_socket.receive(packet, sender, port);

        if (status == sf::Socket::Status::Done && sender.has_value()) {
            LocalNetworkMessage msg;
            uint32_t dataSize = 0;

            if (packet >> msg.type >> msg.sequence >> msg.senderId >> dataSize) {
                constexpr uint32_t kMaxPayloadBytes = 65536u;
                if (dataSize > kMaxPayloadBytes) {
                    continue;
                }
                msg.data.resize(dataSize);
                bool ok = true;
                for (uint32_t i = 0; i < dataSize; ++i) {
                    uint8_t byte = 0;
                    if (packet >> byte) {
                        msg.data[i] = byte;
                    } else {
                        ok = false;
                        break;
                    }
                }
                if (ok) {
                    msg.timestamp = std::chrono::steady_clock::now();
                    processMessage(msg, sender.value(), port);
                }
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

// =========================================================
// PROCESSUS DES MESSAGES
// =========================================================
void PeerToPeerLocal::processMessage(const LocalNetworkMessage& msg,
                                      const sf::IpAddress& addr,
                                      unsigned short port) {
    switch (msg.type) {
        case 0: // Données normales
            {
                bool validSender = false;
                {
                    std::lock_guard<std::mutex> lock(m_peerMutex);
                    for (const auto& peer : m_peers) {
                        if (peer.id == msg.senderId && peer.address == addr && peer.port == port) {
                            validSender = true;
                            break;
                        }
                    }
                }
                if (!validSender) break;

                std::lock_guard<std::mutex> lock(m_queueMutex);
                if (m_messageQueue.size() < m_maxQueueSize) {
                    m_messageQueue.push(msg);
                }
            }
            break;

        case 1: // Connexion
            if (m_isHost) {
                if (!m_sessionSecret.empty()) {
                    // Defi-reponse : le secret ne circule jamais sur le reseau
                    const std::string challenge = hmacSha256(m_challengeKey,
                        addr.toString() + ":" + std::to_string(port));
                    if (msg.data.empty()) {
                        LocalNetworkMessage ask;
                        ask.type = 5;
                        ask.sequence = m_sendSeq++;
                        ask.senderId = m_myId.load();
                        ask.data.assign(challenge.begin(), challenge.end());
                        sendToPeer(PeerInfo(addr, port, 0), ask);
                        break;
                    }
                    const std::string expected = hmacSha256(m_sessionSecret, challenge);
                    if (msg.data.size() != expected.size() ||
                        CRYPTO_memcmp(msg.data.data(), expected.data(), expected.size()) != 0) {
                        WIN_LOG_WARNING("Rejected peer connection: invalid session secret");
                        break;
                    }
                }

                int newId = 0;
                PeerInfo newPeer(addr, port, 0);

                {
                    std::lock_guard<std::mutex> lock(m_peerMutex);
                    if (m_peers.size() >= m_maxPeers) {
                        WIN_LOG_WARNING("Rejected peer connection: max peers reached");
                        break;
                    }
                    newId = m_nextPeerId++;
                    newPeer.id = newId;
                    m_peers.push_back(newPeer);
                }

                LocalNetworkMessage ackMsg;
                ackMsg.type = 2;
                ackMsg.sequence = m_sendSeq++;
                ackMsg.senderId = m_myId.load();
                ackMsg.data.resize(sizeof(int));
                std::memcpy(ackMsg.data.data(), &newId, sizeof(int));
                sendToPeer(newPeer, ackMsg);

                if (m_onPeerConnected) m_onPeerConnected(newId);
                WIN_LOG_INFO("Peer " + std::to_string(newId) + " connected");
            }
            break;

        case 2: // Accusé de connexion
            if (!m_isHost && m_myId.load() < 0 && m_hostAddress && addr == *m_hostAddress &&
                port == m_hostPort && msg.data.size() >= sizeof(int)) {
                int assignedId = -1;
                std::memcpy(&assignedId, msg.data.data(), sizeof(int));
                m_myId.store(assignedId);

                PeerInfo hostPeer(addr, port, 0);

                {
                    std::lock_guard<std::mutex> lock(m_peerMutex);
                    m_peers.push_back(hostPeer);
                }

                if (m_onPeerConnected) m_onPeerConnected(0);
                WIN_LOG_INFO("Connected with ID " + std::to_string(assignedId));
            }
            break;

        case 3: // Déconnexion
            {
                int disconnectedId = -1;
                {
                    std::lock_guard<std::mutex> lock(m_peerMutex);
                    for (auto it = m_peers.begin(); it != m_peers.end(); ++it) {
                        if (it->id == msg.senderId && it->address == addr && it->port == port) {
                            disconnectedId = it->id;
                            m_peers.erase(it);
                            break;
                        }
                    }
                }
                if (disconnectedId >= 0) {
                    if (m_onPeerDisconnected) m_onPeerDisconnected(disconnectedId);
                    WIN_LOG_INFO("Peer " + std::to_string(disconnectedId) + " disconnected");
                }
            }
            break;

        case 5: // Defi envoye par l'hote
            if (!m_isHost && m_myId.load() < 0 && !m_sessionSecret.empty() &&
                m_hostAddress && addr == *m_hostAddress && port == m_hostPort) {
                const std::string answer = hmacSha256(m_sessionSecret,
                    std::string(msg.data.begin(), msg.data.end()));
                LocalNetworkMessage reply;
                reply.type = 1;
                reply.sequence = m_sendSeq++;
                reply.senderId = -1;
                reply.data.assign(answer.begin(), answer.end());
                sendToPeer(PeerInfo(addr, port, 0), reply);
            }
            break;

        case 4: // Heartbeat
            {
                std::lock_guard<std::mutex> lock(m_peerMutex);
                for (auto& peer : m_peers) {
                    if (peer.id == msg.senderId && peer.address == addr && peer.port == port) {
                        peer.lastHeartbeat = std::chrono::steady_clock::now();
                        break;
                    }
                }
            }
            break;
    }
}

// =========================================================
// ENVOI
// =========================================================
void PeerToPeerLocal::sendToPeer(const PeerInfo& peer, const LocalNetworkMessage& msg) {
    sf::Packet packet;
    packet << msg.type << msg.sequence << msg.senderId << static_cast<uint32_t>(msg.data.size());
    for (uint8_t byte : msg.data) {
        packet << byte;
    }
    (void)m_socket.send(packet, peer.address, peer.port);
}

void PeerToPeerLocal::sendToAll(const LocalNetworkMessage& msg) {
    std::vector<PeerInfo> peersCopy;
    {
        std::lock_guard<std::mutex> lock(m_peerMutex);
        peersCopy = m_peers;
    }
    for (const auto& peer : peersCopy) {
        sendToPeer(peer, msg);
    }
}

void PeerToPeerLocal::sendToAll(const std::vector<uint8_t>& data) {
    LocalNetworkMessage msg;
    msg.type = 0;
    msg.sequence = m_sendSeq++;
    msg.senderId = m_myId.load();
    msg.data = data;
    sendToAll(msg);
}

void PeerToPeerLocal::sendToPeer(int peerId, const std::vector<uint8_t>& data) {
    PeerInfo target;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_peerMutex);
        for (const auto& peer : m_peers) {
            if (peer.id == peerId) {
                target = peer;
                found = true;
                break;
            }
        }
    }
    if (found) {
        LocalNetworkMessage msg;
        msg.type = 0;
        msg.sequence = m_sendSeq++;
        msg.senderId = m_myId.load();
        msg.data = data;
        sendToPeer(target, msg);
    }
}

void PeerToPeerLocal::sendChat(const std::string& message) {
    std::vector<uint8_t> data(message.begin(), message.end());
    sendToAll(data);
}

// =========================================================
// HEARTBEAT
// =========================================================
void PeerToPeerLocal::sendHeartbeat() {
    LocalNetworkMessage msg;
    msg.type = 4;
    msg.sequence = m_sendSeq++;
    msg.senderId = m_myId.load();
    sendToAll(msg);
}

void PeerToPeerLocal::checkHeartbeats() {
    auto now = std::chrono::steady_clock::now();
    std::vector<int> timedOutIds;

    {
        std::lock_guard<std::mutex> lock(m_peerMutex);
        for (auto it = m_peers.begin(); it != m_peers.end();) {
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - it->lastHeartbeat).count();
            if (elapsed > 5) {
                timedOutIds.push_back(it->id);
                it = m_peers.erase(it);
            } else {
                ++it;
            }
        }
    }

    for (int id : timedOutIds) {
        if (m_onPeerDisconnected) m_onPeerDisconnected(id);
        WIN_LOG_WARNING("Peer " + std::to_string(id) + " timed out");
    }
}

// =========================================================
// DÉMARRAGE / ARRÊT
// =========================================================
bool PeerToPeerLocal::host(unsigned short port) {
    if (m_running) stop();

    if (m_socket.bind(port) != sf::Socket::Status::Done) {
        if (m_onError) m_onError("Failed to bind port " + std::to_string(port));
        return false;
    }

    unsigned char random[32];
    if (RAND_bytes(random, sizeof(random)) != 1) {
        m_socket.unbind();
        if (m_onError) m_onError("Failed to generate challenge key");
        return false;
    }
    m_challengeKey.assign(reinterpret_cast<const char*>(random), sizeof(random));

    m_isHost = true;
    m_myId.store(0);
    m_nextPeerId = 1;
    m_port = port;
    m_lastHeartbeat = std::chrono::steady_clock::now();
    m_running = true;
    m_receiveThread = std::thread(&PeerToPeerLocal::receiveLoop, this);

    WIN_LOG_INFO("Hosting on port " + std::to_string(port));
    return true;
}

bool PeerToPeerLocal::join(const std::string& hostIp, unsigned short port) {
    if (m_running) stop();

    const auto targetIp = stringToIp(hostIp);
    if (!targetIp) {
        if (m_onError) m_onError("Invalid host address: " + hostIp);
        return false;
    }

    if (m_socket.bind(0) != sf::Socket::Status::Done) {
        if (m_onError) m_onError("Failed to bind port");
        return false;
    }

    m_isHost = false;
    m_myId.store(-1);
    m_nextPeerId = 1;
    m_port = m_socket.getLocalPort();
    m_lastHeartbeat = std::chrono::steady_clock::now();
    m_hostAddress = *targetIp;
    m_hostPort = port;
    m_running = true;
    m_receiveThread = std::thread(&PeerToPeerLocal::receiveLoop, this);


    LocalNetworkMessage connectMsg;
    connectMsg.type = 1;
    connectMsg.sequence = m_sendSeq++;
    connectMsg.senderId = -1;

    sf::Packet packet;
    packet << connectMsg.type << connectMsg.sequence << connectMsg.senderId << static_cast<uint32_t>(0);
    (void)m_socket.send(packet, *targetIp, port);

    WIN_LOG_INFO("Connecting to " + hostIp + ":" + std::to_string(port));
    return true;
}

void PeerToPeerLocal::stop() {
    if (!m_running) return;

    if (m_myId.load() >= 0) {
        LocalNetworkMessage disconnectMsg;
        disconnectMsg.type = 3;
        disconnectMsg.sequence = m_sendSeq++;
        disconnectMsg.senderId = m_myId.load();
        sendToAll(disconnectMsg);
    }

    m_running = false;
    if (m_receiveThread.joinable()) {
        m_receiveThread.join();
    }
    m_socket.unbind();

    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        while (!m_messageQueue.empty()) m_messageQueue.pop();
    }

    {
        std::lock_guard<std::mutex> lock(m_peerMutex);
        m_peers.clear();
    }

    WIN_LOG_INFO("Network stopped");
}

// =========================================================
// UPDATE
// =========================================================
void PeerToPeerLocal::update() {
    if (!m_running) return;

    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::seconds>(now - m_lastHeartbeat).count() >= 2) {
        m_lastHeartbeat = now;
        sendHeartbeat();
        checkHeartbeats();
    }

    std::queue<LocalNetworkMessage> localQueue;
    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        std::swap(localQueue, m_messageQueue);
    }

    const int myId = m_myId.load();
    while (!localQueue.empty()) {
        const auto& msg = localQueue.front();
        if (m_onReceive && msg.senderId != myId) {
            m_onReceive(msg.senderId, msg.data);
        }
        localQueue.pop();
    }
}

// =========================================================
// UTILITAIRES
// =========================================================
int PeerToPeerLocal::getPeerCount() const {
    std::lock_guard<std::mutex> lock(m_peerMutex);
    return static_cast<int>(m_peers.size());
}

std::vector<int> PeerToPeerLocal::getPeerIds() const {
    std::lock_guard<std::mutex> lock(m_peerMutex);
    std::vector<int> ids;
    for (const auto& peer : m_peers) {
        ids.push_back(peer.id);
    }
    return ids;
}

} // namespace Network
} // namespace win
