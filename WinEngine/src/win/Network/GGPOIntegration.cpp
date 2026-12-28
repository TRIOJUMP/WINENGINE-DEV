// win/Network/GGPOIntegration.cpp
#include <win/Network/GGPOIntegration.hpp>
#include <win/Utils/Logger.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdarg>
#include <vector>

namespace win {
namespace Network {

// =========================================================
// FORMAT COMPACT POUR GGPO (<= GAMEINPUT_MAX_BYTES = 9)
// =========================================================
#pragma pack(push, 1)
struct CompactGGPOInput {
    uint32_t buttons = 0;
    int8_t leftStickX = 0;
    int8_t leftStickY = 0;
    int8_t rightStickX = 0;
    int8_t rightStickY = 0;
};
#pragma pack(pop)

static_assert(sizeof(CompactGGPOInput) == 8, "CompactGGPOInput must be 8 bytes");

static int8_t quantizeAxis(float v) {
    float clamped = std::max(-1.0f, std::min(1.0f, v));
    return static_cast<int8_t>(std::lround(clamped * 127.0f));
}

static float dequantizeAxis(int8_t v) {
    return static_cast<float>(v) / 127.0f;
}

static CompactGGPOInput packGameInput(const GameInput& in) {
    CompactGGPOInput out;
    out.buttons = in.buttons;
    out.leftStickX = quantizeAxis(in.leftStickX);
    out.leftStickY = quantizeAxis(in.leftStickY);
    out.rightStickX = quantizeAxis(in.rightStickX);
    out.rightStickY = quantizeAxis(in.rightStickY);
    return out;
}

static GameInput unpackGameInput(const CompactGGPOInput& in, FrameNumber frame, uint8_t playerId) {
    GameInput out;
    out.frame = frame;
    out.buttons = in.buttons;
    out.leftStickX = dequantizeAxis(in.leftStickX);
    out.leftStickY = dequantizeAxis(in.leftStickY);
    out.rightStickX = dequantizeAxis(in.rightStickX);
    out.rightStickY = dequantizeAxis(in.rightStickY);
    out.playerId = playerId;
    out.hash = out.calculateHash();
    return out;
}

// =========================================================
// GGPO has no callback user-data field; give every session distinct static thunks.
std::mutex GGPOIntegration::s_callbackMutex;
std::array<GGPOIntegration*, GGPOIntegration::CallbackSlotCount>
    GGPOIntegration::s_callbackInstances{};

int GGPOIntegration::reserveCallbackSlot(GGPOIntegration* instance) {
    std::lock_guard<std::mutex> lock(s_callbackMutex);
    for (std::size_t i = 0; i < s_callbackInstances.size(); ++i) {
        if (!s_callbackInstances[i]) {
            s_callbackInstances[i] = instance;
            return static_cast<int>(i);
        }
    }
    return -1;
}

void GGPOIntegration::releaseCallbackSlot(int slot, GGPOIntegration* instance) {
    if (slot < 0 || static_cast<std::size_t>(slot) >= s_callbackInstances.size()) return;
    std::lock_guard<std::mutex> lock(s_callbackMutex);
    if (s_callbackInstances[static_cast<std::size_t>(slot)] == instance)
        s_callbackInstances[static_cast<std::size_t>(slot)] = nullptr;
}

template<std::size_t Slot>
GGPOIntegration* GGPOIntegration::callbackInstance() {
    std::lock_guard<std::mutex> lock(s_callbackMutex);
    return s_callbackInstances[Slot];
}

template<std::size_t Slot>
bool GGPOIntegration::configureCallbacks(int slot, GGPOSessionCallbacks& callbacks) {
    if (slot == static_cast<int>(Slot)) {
        callbacks.begin_game = onBeginGame<Slot>;
        callbacks.save_game_state = onSaveState<Slot>;
        callbacks.load_game_state = onLoadState<Slot>;
        callbacks.log_game_state = onLogState<Slot>;
        callbacks.free_buffer = onFreeBuffer<Slot>;
        callbacks.advance_frame = onAdvanceFrame<Slot>;
        callbacks.on_event = onEvent<Slot>;
        return true;
    }
    if constexpr (Slot + 1 < CallbackSlotCount)
        return configureCallbacks<Slot + 1>(slot, callbacks);
    return false;
}

bool GGPOIntegration::bindCallbackSlot(int slot) {
    m_callbackSlot = slot;
    memset(&m_callbacks, 0, sizeof(m_callbacks));
    return configureCallbacks<0>(slot, m_callbacks);
}

// =========================================================
// CALLBACKS STATIQUES GGPO (signatures exactes de ggponet.h)
// =========================================================
template<std::size_t Slot>
bool __cdecl GGPOIntegration::onBeginGame(const char* game) {
    WIN_LOG_INFO("GGPO: begin_game: " + std::string(game ? game : ""));
    if (GGPOIntegration* self = callbackInstance<Slot>()) {
        return self->m_game && self->m_game->beginGame(game);
    }
    return true;
}

template<std::size_t Slot>
bool __cdecl GGPOIntegration::onSaveState(unsigned char** buffer, int* len, int* checksum, int frame) {
    if (GGPOIntegration* self = callbackInstance<Slot>(); self && self->m_game) {
        self->m_game->saveState(buffer, len, checksum, frame);
        return true;
    }
    return false;
}

template<std::size_t Slot>
bool __cdecl GGPOIntegration::onLoadState(unsigned char* buffer, int len) {
    if (GGPOIntegration* self = callbackInstance<Slot>(); self && self->m_game) {
        self->m_game->loadState(buffer, len);
        return true;
    }
    return false;
}

template<std::size_t Slot>
bool __cdecl GGPOIntegration::onLogState(char* filename, unsigned char* buffer, int len) {
    if (GGPOIntegration* self = callbackInstance<Slot>(); self && self->m_game) {
        self->m_game->logState(filename, buffer, len);
        return true;
    }
    return false;
}

template<std::size_t Slot>
void __cdecl GGPOIntegration::onFreeBuffer(void* buffer) {
    if (GGPOIntegration* self = callbackInstance<Slot>(); self && self->m_game) {
        self->m_game->freeBuffer(buffer);
    }
}

template<std::size_t Slot>
bool __cdecl GGPOIntegration::onAdvanceFrame(int flags) {
    if (GGPOIntegration* self = callbackInstance<Slot>(); self && self->m_game) {
        self->m_game->advanceFrame(flags);
        self->m_currentFrame++;
        return true;
    }
    return false;
}

template<std::size_t Slot>
bool __cdecl GGPOIntegration::onEvent(GGPOEvent* info) {
    GGPOIntegration* self = callbackInstance<Slot>();
    if (!info) return true;

    switch (info->code) {
        case GGPO_EVENTCODE_CONNECTED_TO_PEER:
            WIN_LOG_INFO("GGPO: Connected to peer " + std::to_string(info->u.connected.player));
            break;

        case GGPO_EVENTCODE_SYNCHRONIZING_WITH_PEER:
            WIN_LOG_INFO("GGPO: Synchronizing with peer " + std::to_string(info->u.synchronizing.player) +
                         " (" + std::to_string(info->u.synchronizing.count) + "/" +
                         std::to_string(info->u.synchronizing.total) + ")");
            if (self) self->m_synchronizing = true;
            break;

        case GGPO_EVENTCODE_SYNCHRONIZED_WITH_PEER:
            WIN_LOG_INFO("GGPO: Synchronized with peer " + std::to_string(info->u.synchronized.player));
            if (self) self->m_synchronizing = false;
            break;

        case GGPO_EVENTCODE_RUNNING:
            WIN_LOG_INFO("GGPO: Game is running!");
            if (self) self->m_synchronizing = false;
            break;

        case GGPO_EVENTCODE_DISCONNECTED_FROM_PEER:
            WIN_LOG_INFO("GGPO: Disconnected from peer " + std::to_string(info->u.disconnected.player));
            break;

        case GGPO_EVENTCODE_TIMESYNC:
            WIN_LOG_INFO("GGPO: Timesync - frames ahead: " + std::to_string(info->u.timesync.frames_ahead));
            break;

        case GGPO_EVENTCODE_CONNECTION_INTERRUPTED:
            WIN_LOG_INFO("GGPO: Connection interrupted with peer " + std::to_string(info->u.connection_interrupted.player) +
                         " (timeout: " + std::to_string(info->u.connection_interrupted.disconnect_timeout) + "ms)");
            break;

        case GGPO_EVENTCODE_CONNECTION_RESUMED:
            WIN_LOG_INFO("GGPO: Connection resumed with peer " + std::to_string(info->u.connection_resumed.player));
            break;
    }

    return self && self->m_game ? self->m_game->onEvent(info) : true;
}

// =========================================================
// GGPO INTEGRATION
// =========================================================
GGPOIntegration::GGPOIntegration() {
    memset(&m_callbacks, 0, sizeof(m_callbacks));
}

GGPOIntegration::~GGPOIntegration() {
    shutdown();
}

bool GGPOIntegration::init(IGGPOGame* game, int numPlayers, unsigned short localPort) {
    if (m_running) shutdown();
    if (!game || numPlayers <= 0) return false;

    const int slot = reserveCallbackSlot(this);
    if (slot < 0) {
        WIN_LOG_ERROR("GGPOIntegration: no callback slots are available");
        return false;
    }
    if (!bindCallbackSlot(slot)) {
        releaseCallbackSlot(slot, this);
        m_callbackSlot = -1;
        return false;
    }

    m_game = game;
    m_numPlayers = numPlayers;
    m_localPort = localPort;
    m_inputSize = sizeof(CompactGGPOInput);

    GGPOErrorCode result = ggpo_start_session(&m_ggpo, &m_callbacks, "WinEngine",
                                               numPlayers, m_inputSize, localPort);

    if (result != GGPO_OK) {
        WIN_LOG_ERROR("GGPO start session failed: " + std::to_string(result));
        m_game = nullptr;
        releaseCallbackSlot(slot, this);
        m_callbackSlot = -1;
        return false;
    }

    m_running = true;
    WIN_LOG_INFO("GGPO session started with " + std::to_string(numPlayers) +
                 " players, inputSize=" + std::to_string(m_inputSize) +
                 ", port=" + std::to_string(localPort));
    return true;
}

void GGPOIntegration::shutdown() {
    if (m_ggpo) {
        ggpo_close_session(m_ggpo);
        m_ggpo = nullptr;
    }
    m_game = nullptr;
    if (m_callbackSlot >= 0) {
        releaseCallbackSlot(m_callbackSlot, this);
        m_callbackSlot = -1;
    }
    m_running = false;
    m_synchronizing = false;
    m_players.clear();
    m_currentFrame = 0;
    m_localHandle = GGPO_INVALID_HANDLE;
    m_remoteHandles.clear();
}

bool GGPOIntegration::addLocalPlayer(int playerNum) {
    if (!m_ggpo) return false;

    GGPOPlayer player;
    memset(&player, 0, sizeof(player));
    player.size = sizeof(GGPOPlayer);
    player.type = GGPO_PLAYERTYPE_LOCAL;
    player.player_num = playerNum;

    GGPOErrorCode result = ggpo_add_player(m_ggpo, &player, &m_localHandle);
    if (result != GGPO_OK) {
        WIN_LOG_ERROR("Failed to add local player " + std::to_string(playerNum));
        return false;
    }

    m_players[playerNum] = "local";
    WIN_LOG_INFO("Added local GGPO player " + std::to_string(playerNum));
    return true;
}

bool GGPOIntegration::addRemotePlayer(int playerNum, const std::string& ipAddress, unsigned short port) {
    if (!m_ggpo) return false;

    GGPOPlayer player;
    memset(&player, 0, sizeof(player));
    player.size = sizeof(GGPOPlayer);
    player.type = GGPO_PLAYERTYPE_REMOTE;
    player.player_num = playerNum;
    strncpy(player.u.remote.ip_address, ipAddress.c_str(), sizeof(player.u.remote.ip_address) - 1);
    player.u.remote.port = port;

    GGPOPlayerHandle handle;
    GGPOErrorCode result = ggpo_add_player(m_ggpo, &player, &handle);
    if (result != GGPO_OK) {
        WIN_LOG_ERROR("Failed to add remote player " + std::to_string(playerNum));
        return false;
    }

    m_remoteHandles[playerNum] = handle;
    m_players[playerNum] = ipAddress;
    WIN_LOG_INFO("Added remote GGPO player " + std::to_string(playerNum) +
                 " (" + ipAddress + ":" + std::to_string(port) + ")");
    return true;
}

void GGPOIntegration::removePlayer(int playerNum) {
    auto it = m_players.find(playerNum);
    if (it != m_players.end()) {
        m_players.erase(it);
    }
    auto hit = m_remoteHandles.find(playerNum);
    if (hit != m_remoteHandles.end()) {
        if (m_ggpo) {
            ggpo_disconnect_player(m_ggpo, hit->second);
        }
        m_remoteHandles.erase(hit);
    }
}

void GGPOIntegration::clearPlayers() {
    if (m_ggpo) {
        for (auto& pair : m_remoteHandles) {
            ggpo_disconnect_player(m_ggpo, pair.second);
        }
    }
    m_players.clear();
    m_remoteHandles.clear();
}

void GGPOIntegration::setLocalInput(const GameInput& input) {
    m_localInput = input;
    m_localInput.hash = input.calculateHash();
}

void GGPOIntegration::synchronizeInputs() {
    if (!m_running || !m_ggpo || m_localHandle == GGPO_INVALID_HANDLE) return;

    m_localInput.frame = m_currentFrame;
    CompactGGPOInput compact = packGameInput(m_localInput);
    ggpo_add_local_input(m_ggpo, m_localHandle, &compact, m_inputSize);
}

bool GGPOIntegration::getSynchronizedInputs(GameInput* inputs, int numPlayers, int* disconnectFlags) {
    if (!m_running || !m_ggpo || !inputs || numPlayers <= 0) return false;

    std::vector<CompactGGPOInput> compactInputs(static_cast<size_t>(numPlayers));
    GGPOErrorCode res = ggpo_synchronize_input(m_ggpo, compactInputs.data(), m_inputSize * numPlayers, disconnectFlags);
    if (res != GGPO_OK) return false;

    for (int i = 0; i < numPlayers; ++i) {
        inputs[i] = unpackGameInput(compactInputs[static_cast<size_t>(i)], m_currentFrame, static_cast<uint8_t>(i));
    }
    return true;
}

void GGPOIntegration::idle(int timeoutMs) {
    if (!m_running || !m_ggpo) return;
    ggpo_idle(m_ggpo, timeoutMs);
}

void GGPOIntegration::advanceFrame() {
    if (!m_running || !m_ggpo) return;

    synchronizeInputs();
    ggpo_advance_frame(m_ggpo);
}

void GGPOIntegration::disconnectPlayer(int playerNum) {
    if (!m_ggpo) return;
    auto it = m_remoteHandles.find(playerNum);
    if (it != m_remoteHandles.end()) {
        ggpo_disconnect_player(m_ggpo, it->second);
    }
}

void GGPOIntegration::setFrameDelay(int playerNum, int delay) {
    if (!m_ggpo) return;
    auto it = m_remoteHandles.find(playerNum);
    if (it != m_remoteHandles.end()) {
        ggpo_set_frame_delay(m_ggpo, it->second, delay);
    }
}

void GGPOIntegration::setDisconnectTimeout(int timeoutMs) {
    if (!m_ggpo) return;
    ggpo_set_disconnect_timeout(m_ggpo, timeoutMs);
}

void GGPOIntegration::setDisconnectNotifyStart(int timeoutMs) {
    if (!m_ggpo) return;
    ggpo_set_disconnect_notify_start(m_ggpo, timeoutMs);
}

bool GGPOIntegration::getNetworkStats(int playerNum, GGPONetworkStats& stats) {
    if (!m_ggpo) return false;
    auto it = m_remoteHandles.find(playerNum);
    if (it != m_remoteHandles.end()) {
        return ggpo_get_network_stats(m_ggpo, it->second, &stats) == GGPO_OK;
    }
    return false;
}

void GGPOIntegration::log(const char* fmt, ...) {
    if (!m_ggpo) return;
    va_list args;
    va_start(args, fmt);
    ggpo_logv(m_ggpo, fmt, args);
    va_end(args);
}

} // namespace Network
} // namespace win