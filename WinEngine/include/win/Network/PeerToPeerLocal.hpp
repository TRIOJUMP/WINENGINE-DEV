// win/Network/PeerToPeerLocal.hpp
#pragma once
#include <SFML/Network.hpp>
#include <functional>
#include <vector>
#include <string>
#include <thread>
#include <atomic>
#include <queue>
#include <mutex>
#include <chrono>

namespace win {
namespace Network {

struct LocalNetworkMessage {
    uint32_t type = 0;
    uint32_t sequence = 0;
    int senderId = -1;
    std::vector<uint8_t> data;
    std::chrono::steady_clock::time_point timestamp;
};

struct PeerInfo {
    sf::IpAddress address;
    unsigned short port = 0;
    int id = -1;
    std::chrono::steady_clock::time_point lastHeartbeat;
    bool connected = false;

    PeerInfo() : address(sf::IpAddress::LocalHost), port(0), id(-1),
                 lastHeartbeat(std::chrono::steady_clock::now()), connected(false) {}

    PeerInfo(const sf::IpAddress& addr, unsigned short p, int i)
        : address(addr), port(p), id(i),
          lastHeartbeat(std::chrono::steady_clock::now()), connected(true) {}
};

class PeerToPeerLocal {
private:
    sf::UdpSocket m_socket;
    std::atomic<bool> m_running{false};
    std::thread m_receiveThread;

    std::queue<LocalNetworkMessage> m_messageQueue;
    mutable std::mutex m_queueMutex;
    mutable std::mutex m_peerMutex;

    std::atomic<int> m_myId{0};
    bool m_isHost = false;
    unsigned short m_port = 0;
    int m_nextPeerId = 1;

    std::vector<PeerInfo> m_peers;
    std::string m_sessionSecret;
    std::string m_challengeKey;   // aleatoire, renouvele a chaque host()
    std::optional<sf::IpAddress> m_hostAddress;
    unsigned short m_hostPort = 0;
    size_t m_maxQueueSize = 1024;
    size_t m_maxPeers = 16;

    std::atomic<uint32_t> m_sendSeq{0};
    std::chrono::steady_clock::time_point m_lastHeartbeat;

    std::function<void(int, const std::vector<uint8_t>&)> m_onReceive;
    std::function<void(int)> m_onPeerConnected;
    std::function<void(int)> m_onPeerDisconnected;
    std::function<void(const std::string&)> m_onError;

    void receiveLoop();
    void sendToPeer(const PeerInfo& peer, const LocalNetworkMessage& msg);
    void sendToAll(const LocalNetworkMessage& msg);
    void processMessage(const LocalNetworkMessage& msg, const sf::IpAddress& addr, unsigned short port);
    void sendHeartbeat();
    void checkHeartbeats();
    std::optional<sf::IpAddress> stringToIp(const std::string& ipStr);

public:
    PeerToPeerLocal();
    ~PeerToPeerLocal();

    bool host(unsigned short port = 12345);
    bool join(const std::string& hostIp, unsigned short port = 12345);
    void stop();

    void setSessionSecret(const std::string& secret) { m_sessionSecret = secret; }
    void setMaxQueueSize(size_t maxSize) { m_maxQueueSize = maxSize; }
    void setMaxPeers(size_t maxPeers) { m_maxPeers = maxPeers; }

    bool isRunning() const { return m_running; }
    bool isHost() const { return m_isHost; }
    int getMyId() const { return m_myId.load(); }
    int getPeerCount() const;
    std::vector<int> getPeerIds() const;

    void sendToAll(const std::vector<uint8_t>& data);
    void sendToPeer(int peerId, const std::vector<uint8_t>& data);
    void sendChat(const std::string& message);

    void update();

    void onReceive(std::function<void(int, const std::vector<uint8_t>&)> cb) { m_onReceive = cb; }
    void onPeerConnected(std::function<void(int)> cb) { m_onPeerConnected = cb; }
    void onPeerDisconnected(std::function<void(int)> cb) { m_onPeerDisconnected = cb; }
    void onError(std::function<void(const std::string&)> cb) { m_onError = cb; }
};

} // namespace Network
} // namespace win
