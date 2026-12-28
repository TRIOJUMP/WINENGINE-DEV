#ifdef _WIN32
#include <winsock2.h>
#endif

#include <ggponet.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

namespace {

constexpr int PlayerCount = 2;
constexpr int FrameTarget = 120;
constexpr int LeadFrames = 5;

struct TestState {
    std::uint32_t frame = 0;
    std::uint32_t reserved = 0;
    std::uint64_t checksum = 1469598103934665603ull;
};

static_assert(sizeof(TestState) == 16);

std::ofstream* g_logFile = nullptr;

void logLine(const std::string& line);

#ifdef _WIN32
class WinsockLifetime {
public:
    bool start() {
        WSADATA data{};
        const int result = WSAStartup(MAKEWORD(2, 2), &data);
        if (result != 0) {
            logLine("WSAStartup failed with code " + std::to_string(result) + ".");
            return false;
        }
        m_started = true;
        logLine("Winsock initialized (2.2).");
        return true;
    }

    ~WinsockLifetime() {
        if (m_started) {
            WSACleanup();
        }
    }

private:
    bool m_started = false;
};
#endif

void logLine(const std::string& line) {
    std::cout << line << std::endl;
    if (g_logFile) {
        *g_logFile << line << std::endl;
    }
}

const char* eventName(GGPOEventCode code) {
    switch (code) {
    case GGPO_EVENTCODE_CONNECTED_TO_PEER: return "connected";
    case GGPO_EVENTCODE_SYNCHRONIZING_WITH_PEER: return "synchronizing";
    case GGPO_EVENTCODE_SYNCHRONIZED_WITH_PEER: return "synchronized";
    case GGPO_EVENTCODE_RUNNING: return "running";
    case GGPO_EVENTCODE_DISCONNECTED_FROM_PEER: return "disconnected";
    case GGPO_EVENTCODE_TIMESYNC: return "timesync";
    case GGPO_EVENTCODE_CONNECTION_INTERRUPTED: return "connection-interrupted";
    case GGPO_EVENTCODE_CONNECTION_RESUMED: return "connection-resumed";
    }
    return "unknown";
}

class Peer {
public:
    Peer(int slot, int localPlayer)
        : m_slot(slot), m_localPlayer(localPlayer) {
        s_peers[static_cast<std::size_t>(slot)] = this;
        std::memset(&m_callbacks, 0, sizeof(m_callbacks));
        if (slot == 0) {
            m_callbacks.begin_game = onBeginGame<0>;
            m_callbacks.save_game_state = onSaveState<0>;
            m_callbacks.load_game_state = onLoadState<0>;
            m_callbacks.log_game_state = onLogState<0>;
            m_callbacks.free_buffer = onFreeBuffer<0>;
            m_callbacks.advance_frame = onAdvanceFrame<0>;
            m_callbacks.on_event = onEvent<0>;
        } else {
            m_callbacks.begin_game = onBeginGame<1>;
            m_callbacks.save_game_state = onSaveState<1>;
            m_callbacks.load_game_state = onLoadState<1>;
            m_callbacks.log_game_state = onLogState<1>;
            m_callbacks.free_buffer = onFreeBuffer<1>;
            m_callbacks.advance_frame = onAdvanceFrame<1>;
            m_callbacks.on_event = onEvent<1>;
        }
    }

    ~Peer() {
        close();
        s_peers[static_cast<std::size_t>(m_slot)] = nullptr;
    }

    bool createSession(unsigned short localPort) {
        logLine(label() + " creating session.");
        const GGPOErrorCode started = ggpo_start_session(
            &m_session, &m_callbacks, "WinEngineGGPOHarness",
            PlayerCount, sizeof(int), localPort);
        if (started != GGPO_OK) {
            fail("ggpo_start_session failed: " + std::to_string(started));
            return false;
        }
        logLine(label() + " session created.");

        ggpo_set_disconnect_timeout(m_session, 10000);
        ggpo_set_disconnect_notify_start(m_session, 5000);
        m_localPort = localPort;
        return true;
    }

    bool addPlayers(unsigned short remotePort) {
        if (!m_session) {
            fail("cannot add players before creating the session socket");
            return false;
        }
        for (int playerNumber = 1; playerNumber <= PlayerCount; ++playerNumber) {
            GGPOPlayer player{};
            player.size = sizeof(GGPOPlayer);
            player.player_num = playerNumber;
            if (playerNumber == m_localPlayer) {
                player.type = GGPO_PLAYERTYPE_LOCAL;
            } else {
                player.type = GGPO_PLAYERTYPE_REMOTE;
                std::strncpy(player.u.remote.ip_address, "127.0.0.1",
                             sizeof(player.u.remote.ip_address) - 1);
                player.u.remote.port = remotePort;
            }

            GGPOPlayerHandle handle = GGPO_INVALID_HANDLE;
            const GGPOErrorCode added = ggpo_add_player(m_session, &player, &handle);
            if (added != GGPO_OK) {
                fail("ggpo_add_player failed for player " +
                     std::to_string(playerNumber) + ": " + std::to_string(added));
                return false;
            }
            logLine(label() + " added player " + std::to_string(playerNumber) + ".");
            if (player.type == GGPO_PLAYERTYPE_LOCAL) {
                m_localHandle = handle;
            }
        }

        logLine(label() + " players configured on UDP " + std::to_string(m_localPort) +
                "; local player " + std::to_string(m_localPlayer) +
                ", peer port " + std::to_string(remotePort));
        return true;
    }

    void close() {
        if (m_session) {
            ggpo_close_session(m_session);
            m_session = nullptr;
        }
    }

    void idle() {
        if (m_session) {
            const GGPOErrorCode result = ggpo_idle(m_session, 0);
            if (result != GGPO_OK) {
                fail("ggpo_idle failed: " + std::to_string(result));
            }
        }
    }

    bool stepNormalFrame() {
        if (!m_session || !m_running) {
            return false;
        }
        if (!m_pendingInput) {
            int input = makeInput(m_nextInputFrame, m_localPlayer);
            const GGPOErrorCode added =
                ggpo_add_local_input(m_session, m_localHandle,
                                     &input, sizeof(input));
            if (added != GGPO_OK) {
                if (added != GGPO_ERRORCODE_PREDICTION_THRESHOLD) {
                    fail("ggpo_add_local_input failed: " + std::to_string(added));
                }
                return false;
            }
            m_pendingInput = true;
        }

        int inputs[PlayerCount]{};
        int disconnectFlags = 0;
        const GGPOErrorCode synchronized = ggpo_synchronize_input(
            m_session, inputs, sizeof(inputs), &disconnectFlags);
        if (synchronized != GGPO_OK) {
            if (synchronized != GGPO_ERRORCODE_NOT_SYNCHRONIZED) {
                fail("ggpo_synchronize_input failed: " +
                     std::to_string(synchronized));
            }
            return false;
        }

        simulate(inputs);
        const GGPOErrorCode advanced = ggpo_advance_frame(m_session);
        if (advanced != GGPO_OK) {
            fail("ggpo_advance_frame failed: " + std::to_string(advanced));
            return false;
        }
        m_pendingInput = false;
        ++m_nextInputFrame;
        ++m_normalFrames;
        return true;
    }

    void logSummary() const {
        logLine(label() + " summary: events connected=" +
                std::to_string(m_connectedEvents) + ", synchronizing=" +
                std::to_string(m_synchronizingEvents) + ", synchronized=" +
                std::to_string(m_synchronizedEvents) + ", running=" +
                std::to_string(m_runningEvents) + "; frames simulated=" +
                std::to_string(m_state.frame) + ", normal=" +
                std::to_string(m_normalFrames) + ", rollback replays=" +
                std::to_string(m_rollbackFrames) + ", saves=" +
                std::to_string(m_saveCalls) + ", loads=" +
                std::to_string(m_loadCalls));
    }

    bool isRunning() const { return m_running; }
    bool hasError() const { return !m_error.empty(); }
    const std::string& error() const { return m_error; }
    const TestState& state() const { return m_state; }
    int loadCalls() const { return m_loadCalls; }
    int rollbackFrames() const { return m_rollbackFrames; }
    std::uint32_t simulatedFrame() const { return m_state.frame; }

private:
    int m_slot;
    int m_localPlayer;
    unsigned short m_localPort = 0;
    GGPOSession* m_session = nullptr;
    GGPOSessionCallbacks m_callbacks{};
    GGPOPlayerHandle m_localHandle = GGPO_INVALID_HANDLE;
    TestState m_state;
    std::uint32_t m_nextInputFrame = 0;
    bool m_pendingInput = false;
    bool m_running = false;
    int m_connectedEvents = 0;
    int m_synchronizingEvents = 0;
    int m_synchronizedEvents = 0;
    int m_runningEvents = 0;
    int m_saveCalls = 0;
    int m_loadCalls = 0;
    int m_normalFrames = 0;
    int m_rollbackFrames = 0;
    std::string m_error;

    static std::array<Peer*, PlayerCount> s_peers;

    std::string label() const {
        return "[Peer " + std::to_string(m_slot + 1) + "]";
    }

    void fail(const std::string& message) {
        if (m_error.empty()) {
            m_error = message;
            logLine(label() + " ERROR: " + message);
        }
    }

    static int makeInput(std::uint32_t frame, int playerNumber) {
        return static_cast<int>((frame + 1) * 31u + playerNumber * 101u);
    }

    void simulate(const int inputs[PlayerCount]) {
        ++m_state.frame;
        const std::uint64_t packed =
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(inputs[0])) << 32) |
            static_cast<std::uint32_t>(inputs[1]);
        m_state.checksum = (m_state.checksum ^ packed) * 1099511628211ull;
    }

    void onEventReceived(GGPOEvent* event) {
        if (!event) {
            return;
        }
        logLine(label() + " EVENT " + eventName(event->code));
        switch (event->code) {
        case GGPO_EVENTCODE_CONNECTED_TO_PEER:
            ++m_connectedEvents;
            break;
        case GGPO_EVENTCODE_SYNCHRONIZING_WITH_PEER:
            ++m_synchronizingEvents;
            break;
        case GGPO_EVENTCODE_SYNCHRONIZED_WITH_PEER:
            ++m_synchronizedEvents;
            break;
        case GGPO_EVENTCODE_RUNNING:
            ++m_runningEvents;
            m_running = true;
            break;
        default:
            break;
        }
    }

    static Peer* instance(std::size_t slot) {
        return s_peers[slot];
    }

    template<std::size_t Slot>
    static bool __cdecl onBeginGame(const char*) {
        return instance(Slot) != nullptr;
    }

    template<std::size_t Slot>
    static bool __cdecl onSaveState(unsigned char** buffer, int* length,
                                    int* checksum, int) {
        Peer* peer = instance(Slot);
        if (!peer || !buffer || !length || !checksum) {
            return false;
        }
        auto* saved = static_cast<unsigned char*>(std::malloc(sizeof(TestState)));
        if (!saved) {
            peer->fail("could not allocate GGPO save state");
            return false;
        }
        std::memcpy(saved, &peer->m_state, sizeof(TestState));
        *buffer = saved;
        *length = sizeof(TestState);
        *checksum = static_cast<int>(peer->m_state.checksum ^
                                     (peer->m_state.checksum >> 32) ^
                                     peer->m_state.frame);
        ++peer->m_saveCalls;
        return true;
    }

    template<std::size_t Slot>
    static bool __cdecl onLoadState(unsigned char* buffer, int length) {
        Peer* peer = instance(Slot);
        if (!peer || !buffer || length != static_cast<int>(sizeof(TestState))) {
            if (peer) {
                peer->fail("GGPO supplied an invalid save-state buffer");
            }
            return false;
        }
        std::memcpy(&peer->m_state, buffer, sizeof(TestState));
        ++peer->m_loadCalls;
        return true;
    }

    template<std::size_t Slot>
    static bool __cdecl onLogState(char*, unsigned char*, int) {
        return instance(Slot) != nullptr;
    }

    template<std::size_t Slot>
    static void __cdecl onFreeBuffer(void* buffer) {
        std::free(buffer);
    }

    template<std::size_t Slot>
    static bool __cdecl onAdvanceFrame(int) {
        Peer* peer = instance(Slot);
        if (!peer || !peer->m_session) {
            return false;
        }
        int inputs[PlayerCount]{};
        int disconnectFlags = 0;
        const GGPOErrorCode synchronized = ggpo_synchronize_input(
            peer->m_session, inputs, sizeof(inputs), &disconnectFlags);
        if (synchronized != GGPO_OK) {
            peer->fail("rollback ggpo_synchronize_input failed: " +
                       std::to_string(synchronized));
            return false;
        }
        peer->simulate(inputs);
        ++peer->m_rollbackFrames;
        const GGPOErrorCode advanced = ggpo_advance_frame(peer->m_session);
        if (advanced != GGPO_OK) {
            peer->fail("rollback ggpo_advance_frame failed: " +
                       std::to_string(advanced));
            return false;
        }
        return true;
    }

    template<std::size_t Slot>
    static bool __cdecl onEvent(GGPOEvent* event) {
        Peer* peer = instance(Slot);
        if (peer) {
            peer->onEventReceived(event);
        }
        return true;
    }
};

std::array<Peer*, PlayerCount> Peer::s_peers{};

void pump(Peer& first, Peer& second) {
    first.idle();
    second.idle();
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

bool waitForRunning(Peer& first, Peer& second) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::seconds(15);
    while ((!first.isRunning() || !second.isRunning()) &&
           std::chrono::steady_clock::now() < deadline) {
        pump(first, second);
        if (first.hasError() || second.hasError()) {
            return false;
        }
    }
    return first.isRunning() && second.isRunning();
}

unsigned short defaultPortBase() {
    const auto ticks = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    return static_cast<unsigned short>(40000 + (ticks % 20000));
}

bool parsePortBase(int argc, char** argv, unsigned short& portBase) {
    if (argc == 1) {
        portBase = defaultPortBase();
        return true;
    }
    if (argc != 2) {
        return false;
    }
    char* end = nullptr;
    const unsigned long value = std::strtoul(argv[1], &end, 10);
    if (end == argv[1] || !end || *end != '\0' ||
        value < 1024 || value > 65534) {
        return false;
    }
    portBase = static_cast<unsigned short>(value);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::filesystem::create_directories("logs");
    std::ofstream logFile("logs/GGPOHarness.log", std::ios::trunc);
    if (!logFile) {
        std::cerr << "Could not open logs/GGPOHarness.log from the current directory.\n";
        return 2;
    }
    g_logFile = &logFile;

    unsigned short portBase = 0;
    if (!parsePortBase(argc, argv, portBase)) {
        logLine("Usage: GGPOHarness [base-udp-port (1024-65534)]");
        return 2;
    }

    logLine("WinEngine GGPO two-peer loopback harness");
    logLine("Transport: real GGPO P2P UDP over 127.0.0.1; no external endpoint.");
    logLine("The test deliberately advances peer 1 ahead to force prediction and rollback.");

#ifdef _WIN32
    WinsockLifetime winsock;
    if (!winsock.start()) {
        logLine("FAIL: Winsock must be initialized before GGPO creates UDP sockets.");
        return 1;
    }
#endif

    Peer first(0, 1);
    Peer second(1, 2);
    const unsigned short secondPort = static_cast<unsigned short>(portBase + 1);
    if (!first.createSession(portBase) || !second.createSession(secondPort) ||
        !first.addPlayers(secondPort) || !second.addPlayers(portBase)) {
        first.logSummary();
        second.logSummary();
        logLine("FAIL: could not start both local GGPO sessions.");
        return 1;
    }

    if (!waitForRunning(first, second)) {
        first.logSummary();
        second.logSummary();
        logLine("FAIL: peers did not reach GGPO_EVENTCODE_RUNNING within 15 seconds.");
        return 1;
    }
    logLine("PASS: both peers connected, synchronized, and entered RUNNING.");

    int leadCompleted = 0;
    const auto leadDeadline = std::chrono::steady_clock::now() +
                              std::chrono::seconds(5);
    while (leadCompleted < LeadFrames &&
           std::chrono::steady_clock::now() < leadDeadline) {
        if (first.stepNormalFrame()) {
            ++leadCompleted;
        }
        pump(first, second);
        if (first.hasError() || second.hasError()) {
            break;
        }
    }
    logLine("Lag phase: peer 1 advanced " + std::to_string(leadCompleted) +
            " frames while peer 2 did not simulate.");

    const auto simulationDeadline = std::chrono::steady_clock::now() +
                                    std::chrono::seconds(15);
    while ((first.simulatedFrame() < FrameTarget ||
            second.simulatedFrame() < FrameTarget) &&
           std::chrono::steady_clock::now() < simulationDeadline &&
           !first.hasError() && !second.hasError()) {
        if (first.simulatedFrame() < FrameTarget) {
            first.stepNormalFrame();
        }
        if (second.simulatedFrame() < FrameTarget) {
            second.stepNormalFrame();
        }
        pump(first, second);
    }
    for (int i = 0; i < 50; ++i) {
        pump(first, second);
    }

    first.logSummary();
    second.logSummary();
    const bool rollbackObserved = first.loadCalls() > 0 ||
                                 second.loadCalls() > 0;
    const bool reachedFrameTarget =
        first.simulatedFrame() >= FrameTarget &&
        second.simulatedFrame() >= FrameTarget;
    const bool converged =
        first.state().frame == second.state().frame &&
        first.state().checksum == second.state().checksum;
    const bool passed = !first.hasError() && !second.hasError() &&
                        leadCompleted == LeadFrames && rollbackObserved &&
                        reachedFrameTarget && converged;

    logLine(std::string("Rollback observed: ") +
            (rollbackObserved ? "yes (state load callback ran)" : "NO"));
    logLine(std::string("Peers converged: ") + (converged ? "yes" : "NO"));
    logLine(passed ? "PASS: real GGPO frames, rollback, and deterministic state convergence."
                   : "FAIL: loopback frame/rollback/convergence requirements were not met.");
    g_logFile = nullptr;
    logFile.close();
    return passed ? 0 : 1;
}
