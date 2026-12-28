// win/Network/GGPOIntegration.hpp
#pragma once
#include "NetworkTypes.hpp"
#include <ggponet.h>
#include <functional>
#include <unordered_map>
#include <memory>
#include <vector>
#include <array>
#include <mutex>

namespace win {
namespace Network {

// =========================================================
// INTERFACE POUR LE JEU (à implémenter par ton jeu)
// =========================================================
class IGGPOGame {
public:
    virtual ~IGGPOGame() = default;

    virtual bool beginGame(const char* gameName) = 0;
    virtual void advanceFrame(int flags) = 0;
    virtual void saveState(unsigned char** buffer, int* len, int* checksum, int frame) = 0;
    virtual void loadState(unsigned char* buffer, int len) = 0;
    virtual void logState(char* filename, unsigned char* buffer, int len) = 0;
    virtual void freeBuffer(void* buffer) = 0;
    virtual bool onEvent(GGPOEvent* event) = 0;

    virtual void getLocalInput(int playerId, GameInput& input) = 0;
    virtual void applyRemoteInput(int playerId, const GameInput& input) = 0;
};

// =========================================================
// GGPO INTEGRATION MANAGER
// =========================================================
class GGPOIntegration {
    friend struct GGPOIntegrationTestAccess;
private:
    GGPOSession* m_ggpo = nullptr;
    IGGPOGame* m_game = nullptr;
    GGPOSessionCallbacks m_callbacks;
    std::unordered_map<int, std::string> m_players;
    bool m_running = false;
    bool m_synchronizing = false;

    GameInput m_localInput;
    FrameNumber m_currentFrame = 0;
    int m_numPlayers = 0;
    int m_inputSize = sizeof(GameInput);
    unsigned short m_localPort = 0;

    GGPOPlayerHandle m_localHandle = GGPO_INVALID_HANDLE;
    std::unordered_map<int, GGPOPlayerHandle> m_remoteHandles;

    std::function<void(int, const GameInput&)> m_onSendInput;
    std::function<void(FrameNumber, bool)> m_onRollback;
    std::function<void(int, float, float)> m_onNetworkStats;

    static constexpr std::size_t CallbackSlotCount = 32;
    static std::mutex s_callbackMutex;
    static std::array<GGPOIntegration*, CallbackSlotCount> s_callbackInstances;
    int m_callbackSlot = -1;

    static int reserveCallbackSlot(GGPOIntegration* instance);
    static void releaseCallbackSlot(int slot, GGPOIntegration* instance);
    template<std::size_t Slot>
    static GGPOIntegration* callbackInstance();
    template<std::size_t Slot>
    static bool configureCallbacks(int slot, GGPOSessionCallbacks& callbacks);
    bool bindCallbackSlot(int slot);

    template<std::size_t Slot> static bool __cdecl onBeginGame(const char* game);
    template<std::size_t Slot> static bool __cdecl onSaveState(unsigned char** buffer, int* len, int* checksum, int frame);
    template<std::size_t Slot> static bool __cdecl onLoadState(unsigned char* buffer, int len);
    template<std::size_t Slot> static bool __cdecl onLogState(char* filename, unsigned char* buffer, int len);
    template<std::size_t Slot> static void __cdecl onFreeBuffer(void* buffer);
    template<std::size_t Slot> static bool __cdecl onAdvanceFrame(int flags);
    template<std::size_t Slot> static bool __cdecl onEvent(GGPOEvent* info);

public:
    GGPOIntegration();
    ~GGPOIntegration();

    // =========================================================
    // INITIALISATION
    // =========================================================
    bool init(IGGPOGame* game, int numPlayers, unsigned short localPort = 0);
    void shutdown();
    bool isRunning() const { return m_running; }
    bool isSynchronizing() const { return m_synchronizing; }

    // =========================================================
    // JOUEURS
    // =========================================================
    bool addLocalPlayer(int playerNum);
    bool addRemotePlayer(int playerNum, const std::string& ipAddress, unsigned short port);
    void removePlayer(int playerNum);
    void clearPlayers();

    // =========================================================
    // INPUTS
    // =========================================================
    void setLocalInput(const GameInput& input);
    void synchronizeInputs();
    bool getSynchronizedInputs(GameInput* inputs, int numPlayers, int* disconnectFlags);

    // =========================================================
    // UPDATE
    // =========================================================
    void idle(int timeoutMs = 0);
    void advanceFrame();
    void disconnectPlayer(int playerNum);

    // =========================================================
    // CONFIGURATION
    // =========================================================
    void setFrameDelay(int playerNum, int delay);
    void setDisconnectTimeout(int timeoutMs);
    void setDisconnectNotifyStart(int timeoutMs);

    // =========================================================
    // ÉTAT
    // =========================================================
    FrameNumber getCurrentFrame() const { return m_currentFrame; }
    bool getNetworkStats(int playerNum, GGPONetworkStats& stats);
    void log(const char* fmt, ...);

    // =========================================================
    // CALLBACKS
    // =========================================================
    void onSendInput(std::function<void(int, const GameInput&)> cb) { m_onSendInput = cb; }
    void onRollback(std::function<void(FrameNumber, bool)> cb) { m_onRollback = cb; }
    void onNetworkStats(std::function<void(int, float, float)> cb) { m_onNetworkStats = cb; }
};

} // namespace Network
} // namespace win
