#include <win/AI/AIManager.hpp>
#include <win/AI/GOAPPlanner.hpp>
#include <win/AI/SensorySystem.hpp>
#include <win/AI/Pathfinder.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Core/SceneManager.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Core/Window.hpp>
#include <win/Entity/EntityManager.hpp>
#include <win/Graphics/MapLoader.hpp>
#include <win/Gameplay/QuestSystem.hpp>
#include <win/Gameplay/GameFlow.hpp>
#include <win/Gameplay/AchievementSystem.hpp>
#include <win/Effects/ParticleSystem.hpp>
#include <win/Physics/CollisionSystem.hpp>
#include <win/Physics/WorldPhysics.hpp>
#include <win/Resources/ResourceManager.hpp>
#include <win/Utils/SaveManager.hpp>
#include <win/Scripting/LuaManager.hpp>
#include <win/UI/DebugOverlay.hpp>
#include <win/Utils/EventBus.hpp>
#include <win/Utils/FixedTimestep.hpp>
#include <win/Utils/Logger.hpp>
#include <win/Utils/ObjectPool.hpp>
#include <win/Network/NetworkTypes.hpp>
#include <win/Network/PeerToPeerLocal.hpp>
#include <win/Network/GGPOIntegration.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>

namespace win::Network {
struct GGPOIntegrationTestAccess {
    static bool attach(GGPOIntegration& session, IGGPOGame* game) {
        const int slot = GGPOIntegration::reserveCallbackSlot(&session);
        if (slot < 0) return false;
        if (!session.bindCallbackSlot(slot)) {
            GGPOIntegration::releaseCallbackSlot(slot, &session);
            session.m_callbackSlot = -1;
            return false;
        }
        session.m_game = game;
        return true;
    }

    static GGPOSessionCallbacks& callbacks(GGPOIntegration& session) {
        return session.m_callbacks;
    }
};
} // namespace win::Network

namespace {

class CallbackRoutingGame final : public win::Network::IGGPOGame {
public:
    explicit CallbackRoutingGame(unsigned char marker) : marker(marker) {}
    unsigned char marker;
    int beginCalls = 0;
    int advanceCalls = 0;
    int eventCalls = 0;

    bool beginGame(const char*) override { ++beginCalls; return true; }
    void advanceFrame(int) override { ++advanceCalls; }
    void saveState(unsigned char** buffer, int* len, int* checksum, int) override {
        *buffer = new unsigned char[1]{marker};
        *len = 1;
        *checksum = marker;
    }
    void loadState(unsigned char*, int) override {}
    void logState(char*, unsigned char*, int) override {}
    void freeBuffer(void* buffer) override { delete[] static_cast<unsigned char*>(buffer); }
    bool onEvent(GGPOEvent*) override { ++eventCalls; return true; }
    void getLocalInput(int, win::Network::GameInput&) override {}
    void applyRemoteInput(int, const win::Network::GameInput&) override {}
};

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class TestScene final : public win::Scene {
public:
    bool throwOnUpdate = false;
    int enterCount = 0;
    int exitCount = 0;
    int updateCount = 0;

    TestScene(win::SceneManager& sceneManager, win::InputManager& input,
              win::DebugOverlay& debug, win::RenderWindow& window)
        : Scene(sceneManager, input, debug, window) {}

    void onEnter() override { ++enterCount; }
    void onExit() override { ++exitCount; }
    void update(float&) override {
        ++updateCount;
        if (throwOnUpdate) throw std::runtime_error("scene update failure");
    }
    void handleEvents(const sf::Event&) override {}
    void render(sf::RenderWindow&) override {}
};

void testSceneManagerRestoresUpdateStateAfterException() {
    win::SceneManager manager;
    win::InputManager input;
    win::DebugOverlay debug;
    win::RenderWindow window("WinEngine scene lifecycle test", sf::VideoMode({32, 32}),
                             sf::State::Windowed);
    TestScene current(manager, input, debug, window);
    TestScene semiOverlay(manager, input, debug, window);
    TestScene replacement(manager, input, debug, window);

    manager.setScene(current);
    manager.setSemiOverlay(&semiOverlay);
    current.throwOnUpdate = true;
    float dt = 0.016f;
    bool exceptionObserved = false;
    try {
        manager.update(dt, input);
    } catch (const std::runtime_error&) {
        exceptionObserved = true;
    }

    check(exceptionObserved, "SceneManager should propagate scene update exceptions");
    check(!input.areInputsBlocked(),
          "SceneManager should restore input blocking after a semi-overlay scene throws");
    manager.setScene(replacement);
    check(manager.getCurrentScene() == &replacement && current.exitCount == 1,
          "SceneManager should clear its updating state and accept scene changes after an exception");

    manager.update(dt, input);
    check(replacement.updateCount == 1 && !input.areInputsBlocked(),
          "SceneManager should continue updating normally after recovering from an exception");
    input.setInputsBlocked(true);
    manager.update(dt, input);
    check(input.areInputsBlocked(),
          "SceneManager should preserve an input block that existed before a semi-overlay update");
    input.setInputsBlocked(false);
    manager.clear();
}

void testEventBusFilters() {
    win::EventBus bus;
    int filteredCalls = 0;
    int unfilteredCalls = 0;

    bus.subscribeFiltered<win::OnDamage>("combat", [&](const win::OnDamage&) {
        ++filteredCalls;
    });
    bus.subscribe<win::OnDamage>([&](const win::OnDamage&) {
        ++unfilteredCalls;
    });

    bus.publish(win::OnDamage(1, "enemy", "player"));
    check(filteredCalls == 0 && unfilteredCalls == 1,
          "unfiltered publication must not reach filter-specific subscribers");

    bus.publishWithFilter(win::OnDamage(2, "enemy", "player"), "combat");
    bus.publishWithFilter(win::OnDamage(3, "enemy", "player"), "ambient");
    check(filteredCalls == 1 && unfilteredCalls == 3,
          "filtered publication must match only its named subscribers");
}

void testEventBusOnceSubscriptionIsReentrancySafe() {
    win::EventBus bus;
    int calls = 0;
    bus.subscribeOnce<win::OnDamage>([&](const win::OnDamage&) {
        ++calls;
        if (calls == 1) {
            bus.publish(win::OnDamage(1, "nested", "target"));
        }
    });

    bus.publish(win::OnDamage(1, "outer", "target"));
    check(calls == 1,
          "a one-shot EventBus handler must be removed before its callback can republish");
    check(bus.getCount<win::OnDamage>() == 0,
          "a one-shot EventBus handler must be absent after invocation");
}

void testGOAPPlanningCallbacksCanReenter() {
    auto completed = std::make_shared<std::promise<bool>>();
    std::future<bool> result = completed->get_future();
    std::thread worker([completed] {
        try {
            win::AI::GOAPPlanner planner;
            int activationCalls = 0;
            int desirabilityCalls = 0;
            int validatorCalls = 0;
            int conditionalEffectCalls = 0;
            int costCalls = 0;
            win::AI::GOAPGoal goal = planner.createGoal("reentrant", "Reentrant score", 1);
            goal.addTarget("ready", true);
            goal.activationFunc = [&](const win::AI::WorldState& state) {
                ++activationCalls;
                return planner.getGoalCount() == 1 && !state.getBool("ready");
            };
            goal.desirabilityFunc = [&](const win::AI::WorldState&) {
                ++desirabilityCalls;
                return planner.getGoalCount() == 1 ? 1.f : 0.f;
            };
            planner.addGoal(goal);
            planner.setBool("ready", false);
            auto action = planner.createAction("make-ready", "Make ready");
            action->addEffect("ready", true);
            action->setValidator([&](const win::AI::WorldState&) {
                ++validatorCalls;
                return planner.getGoalCount() == 1;
            });
            action->addConditionalEffect([&](const win::AI::WorldState&) {
                ++conditionalEffectCalls;
                return planner.getGoalCount() == 1;
            }, win::AI::WorldState{});
            action->setDynamicCost([&](const win::AI::WorldState&) {
                ++costCalls;
                return planner.getGoalCount() == 1 ? 1.f : 2.f;
            });
            const bool planned = planner.plan();
            completed->set_value(planned && activationCalls > 0 && desirabilityCalls > 0 &&
                                 validatorCalls > 0 && conditionalEffectCalls > 0 &&
                                 costCalls > 0);
        } catch (...) {
            completed->set_exception(std::current_exception());
        }
    });

    if (result.wait_for(std::chrono::seconds(3)) != std::future_status::ready) {
        worker.detach();
        throw std::runtime_error("GOAP planning callbacks deadlocked while reentering the planner");
    }
    worker.join();
    check(result.get(),
          "GOAP score, condition, and cost callbacks should reenter planner queries during planning");
}

void testGOAPAsyncPlanningRejectsStaleWorldState() {
    win::AI::GOAPPlanner planner;
    win::AI::GOAPGoal goal = planner.createGoal("async", "Async goal", 1);
    goal.addTarget("ready", true);
    planner.addGoal(goal);
    planner.setBool("ready", false);

    win::AI::GOAPActionPtr action = planner.createAction("make-ready", "Make ready");
    action->addEffect("ready", true);
    action->setValidator([&](const win::AI::WorldState&) {
        planner.setBool("generation-changed", true);
        return true;
    });

    auto result = planner.planForGoalAsync("async").get();
    check(!result.has_value(),
          "async GOAP should discard a plan if callbacks changed the world state used by its search");
}

void testAIManagerDefersRemovalDuringUpdateAndRecoversFromExceptions() {
    win::AI::AIManager manager;
    win::AI::AIConfig config;
    config.type = win::AI::AIType::Custom;
    const std::string removableId = manager.addCustomAI(config);
    check(!removableId.empty(), "AIManager should register the custom update fixture");

    int removedCallbacks = 0;
    bool removedCallbackReentered = false;
    manager.onAgentRemoved([&](const win::AI::AIInstance& removed) {
        ++removedCallbacks;
        removedCallbackReentered = !manager.hasAI(removed.id);
    });
    manager.getAI(removableId)->onUpdate = [&](const win::AI::AIInstance& current) {
        manager.removeAI(current.id);
    };
    manager.updateNow();
    check(!manager.hasAI(removableId) && removedCallbacks == 1 && removedCallbackReentered,
          "AIManager should defer self-removal until update completes and dispatch removal callbacks unlocked");

    const std::string throwingId = manager.addCustomAI(config);
    int recoveredUpdates = 0;
    manager.getAI(throwingId)->onUpdate = [](const win::AI::AIInstance&) {
        throw std::runtime_error("AI update failure");
    };
    bool exceptionObserved = false;
    try {
        manager.updateNow();
    } catch (const std::runtime_error&) {
        exceptionObserved = true;
    }
    check(exceptionObserved && !manager.isUpdating(),
          "AIManager should propagate update exceptions and restore its update guard");

    manager.getAI(throwingId)->onUpdate = [&](const win::AI::AIInstance&) {
        ++recoveredUpdates;
    };
    manager.updateNow();
    check(recoveredUpdates == 1 && !manager.isUpdating(),
          "AIManager should remain usable after an update callback throws");
}

void testLuaAIAndEventBusBindings() {
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path tempRoot =
        std::filesystem::temp_directory_path() /
        ("winengine-integration-" + std::to_string(unique));

    win::AI::AIManager ai;
    win::EventBus bus;
    int damageEvents = 0;
    bus.subscribe<win::OnDamage>([&](const win::OnDamage& event) {
        damageEvents += event.damage;
    });

    {
        win::LuaManager lua;
        lua.setAIManager(ai);
        lua.setEventBus(bus);

        win::LuaConfig config;
        config.autoScanOnInit = false;
        config.scriptsDirectory = (tempRoot / "scripts").string();
        config.modulesDirectory = (tempRoot / "modules").string();
        check(lua.init(config), "LuaManager should initialize with the injected systems");

        const std::string script =
            "function createAgent() "
            "  Events.publishDamage(3, 'enemy', 'player') "
            "  aiId = AI.addSimple('enemy', 'lua-agent') "
            "  return AI.has(aiId) "
            "end "
            "function queryEntity() return AI.hasForEntity('enemy') end "
            "function removeAgent() AI.remove(aiId) end";
        check(lua.createScript("integration", script), "Lua script should register integrations");

        const win::LuaResult result = lua.call("integration", "createAgent");
        if (!result.success) {
            throw std::runtime_error("Lua AI integration call failed: " + result.error);
        }
        check(result.returnValue.valid() && result.returnValue.as<bool>(),
              "Lua should create and query an AI agent");
        check(ai.getCount() == 1,
              ("Lua should add one AI agent, got " + std::to_string(ai.getCount())).c_str());
        check(ai.hasAIForEntity("enemy"), "Lua should associate its AI with the entity");
        const win::LuaResult entityResult = lua.call("integration", "queryEntity");
        if (!entityResult.success) {
            throw std::runtime_error("Lua entity lookup failed: " + entityResult.error);
        }
        check(entityResult.returnValue.valid() && entityResult.returnValue.as<bool>(),
              "Lua should query an AI agent by entity");
        check(damageEvents == 3, "Lua should publish typed events through the injected EventBus");
        check(ai.getSensorySystem().getAgentCount() == 1,
              "simple AI should own one sensory agent");

        check(lua.createScript("callback-reentry", ""),
              "Lua should create a script for callback reentrancy coverage");
        bool unloadCallbackObservedRemovedScript = false;
        win::LuaScriptCallback unloadCallback;
        unloadCallback.onUnloaded = [&](const std::string& scriptName) {
            unloadCallbackObservedRemovedScript = !lua.isLoaded(scriptName);
        };
        lua.setCallback("callback-reentry", std::move(unloadCallback));
        check(lua.unloadScript("callback-reentry"),
              "Lua should unload a script with an unload callback");
        check(unloadCallbackObservedRemovedScript,
              "Lua unload callbacks should run outside the manager lock after removal");

        bool createCallbackObservedLoadedScript = false;
        win::LuaScriptCallback createCallback;
        createCallback.onLoaded = [&](const std::string& scriptName) {
            createCallbackObservedLoadedScript = lua.isLoaded(scriptName);
        };
        lua.setCallback("callback-create", std::move(createCallback));
        check(lua.createScript("callback-create", ""),
              "Lua should create a script with a reentrant loaded callback");
        check(createCallbackObservedLoadedScript,
              "Lua create callbacks should run after the script state is published and unlocked");

        bool stringLoadCallbackObservedLoadedScript = false;
        win::LuaScriptCallback stringLoadCallback;
        stringLoadCallback.onLoaded = [&](const std::string& scriptName) {
            stringLoadCallbackObservedLoadedScript = lua.isLoaded(scriptName);
        };
        lua.setCallback("callback-string-load", std::move(stringLoadCallback));
        check(lua.loadScriptFromString("callback-string-load", "value = 1"),
              "Lua should load a script from a string");
        check(stringLoadCallbackObservedLoadedScript,
              "Lua string-load callbacks should run outside the manager lock");

        bool createErrorCallbackReentered = false;
        win::LuaScriptCallback createErrorCallback;
        createErrorCallback.onError = [&](const std::string& scriptName, const std::string& details) {
            createErrorCallbackReentered = !lua.isLoaded(scriptName) && !details.empty();
        };
        lua.setCallback("callback-create-error", std::move(createErrorCallback));
        check(!lua.createScript("callback-create-error", "error('create failure')"),
              "Lua should report a failed script creation");
        check(createErrorCallbackReentered,
              "Lua create error callbacks should run outside the manager lock");

        const std::filesystem::path stateScriptPath = tempRoot / "scripts" / "state-preservation.lua";
        const std::filesystem::path errorScriptPath = tempRoot / "scripts" / "load-error.lua";
        auto writeScript = [](const std::filesystem::path& path, const std::string& contents) {
            std::ofstream output(path, std::ios::trunc);
            check(output.is_open(), "Lua regression fixture should open for writing");
            output << contents;
            check(static_cast<bool>(output), "Lua regression fixture should be written");
        };
        bool loadCallbackReentered = false;
        bool reloadCallbackReentered = false;
        bool statePreservedCallbackReentered = false;
        win::LuaScriptCallback loadCallback;
        loadCallback.onLoaded = [&](const std::string& scriptName) {
            loadCallbackReentered = lua.isLoaded(scriptName);
        };
        loadCallback.onReloaded = [&](const std::string& scriptName) {
            reloadCallbackReentered = lua.isLoaded(scriptName);
        };
        loadCallback.onEvent = [&](const std::string& scriptName, win::LuaScriptEvent event,
                                   const std::string&) {
            if (event == win::LuaScriptEvent::StatePreserved) {
                statePreservedCallbackReentered = lua.isLoaded(scriptName);
            }
        };
        lua.setCallback("callback-state", std::move(loadCallback));
        writeScript(stateScriptPath, "value = 10\nfunction getValue() return value end\n");
        check(lua.loadScript("callback-state", stateScriptPath.string()),
              "Lua should load a file-backed script");
        check(loadCallbackReentered,
              "Lua load callbacks should run after the script state is published and unlocked");

        writeScript(stateScriptPath, "value = 20\nfunction getValue() return value end\n");
        check(lua.loadScript("callback-state", stateScriptPath.string()),
              "Lua should reload a file-backed script with state preservation");
        check(statePreservedCallbackReentered && reloadCallbackReentered,
              "Lua state-preservation and reload callbacks should run outside the manager lock");
        const win::LuaResult preservedValue = lua.call("callback-state", "getValue");
        check(preservedValue.success && preservedValue.returnValue.valid() &&
                  preservedValue.returnValue.as<int>() == 10,
              "Lua state preservation should restore the pre-reload global value");

        bool loadErrorCallbackReentered = false;
        win::LuaScriptCallback loadErrorCallback;
        loadErrorCallback.onError = [&](const std::string& scriptName, const std::string& details) {
            loadErrorCallbackReentered = !lua.isLoaded(scriptName) && !details.empty();
        };
        lua.setCallback("callback-load-error", std::move(loadErrorCallback));
        writeScript(errorScriptPath, "error('load failure')\n");
        check(!lua.loadScript("callback-load-error", errorScriptPath.string()),
              "Lua should reject a file that fails during execution");
        check(loadErrorCallbackReentered,
              "Lua load error callbacks should run outside the manager lock");

        bool executeErrorCallbackReentered = false;
        std::string executeErrorDetails;
        win::LuaScriptCallback executeErrorCallback;
        executeErrorCallback.onError = [&](const std::string& scriptName, const std::string& details) {
            executeErrorCallbackReentered = lua.isLoaded(scriptName) && !details.empty();
            executeErrorDetails = details;
        };
        lua.setCallback("callback-execute-error", std::move(executeErrorCallback));
        check(lua.createScript("callback-execute-error",
                               "function failWithArg(value) error('execution failure') end"),
              "Lua should create a script for execution error callback coverage");
        const win::LuaResult executeError =
            lua.call("callback-execute-error", "failWithArg", 1);
        check(!executeError.success && executeErrorCallbackReentered,
              "Lua call error callbacks should run outside the manager lock");
        check(executeErrorDetails.find("execution failure") != std::string::npos,
              "Lua error callbacks should preserve the original error details");
        bool executionErrorRecorded = false;
        for (const win::LuaScriptInfo& info : lua.getAllScriptsInfo()) {
            if (info.name == "callback-execute-error") {
                executionErrorRecorded = info.errorCount > 0 && !info.lastError.empty();
                break;
            }
        }
        check(executionErrorRecorded,
              "Lua error metadata should remain recorded after callback dispatch");

        lua.call("integration", "removeAgent");
        check(ai.getCount() == 0 && ai.getSensorySystem().getAgentCount() == 0,
              "removing AI must remove its owned sensory agent");

        ai.addSimpleAI("first");
        ai.addSimpleAI("second");
        ai.removeAll();
        check(ai.getSensorySystem().getAgentCount() == 0,
              "removing all AI must remove all AI-owned sensory agents");
    }

    std::error_code cleanupError;
    std::filesystem::remove_all(tempRoot, cleanupError);
    check(!cleanupError, "temporary Lua test data should be removable");
}

void testAudioResourceLoadFailure() {
    win::AudioManager audio;
    win::ResourceManager resources;
    resources.setAudioManager(&audio);

    int errors = 0;
    resources.onError([&](const std::string&, const std::string&) { ++errors; });
    check(!resources.loadAudioEngineSound("uninitialized", "missing.wav"),
          "resource loading must fail when the audio engine is not initialized");
    check(!resources.has("uninitialized") && errors == 1,
          "failed audio loads must not register successful resource metadata");
}

void testTickTimerRejectsNonPositiveIntervals() {
    win::TimerManager timers;
    for (float interval : {0.f, -0.1f}) {
        bool rejected = false;
        try {
            timers.addTickTimer("invalid", 1.f, interval, [] {}, [] {});
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        check(rejected, "tick timers should reject intervals that cannot advance their tick deadline");
        check(!timers.exists("invalid"), "invalid tick intervals must not register timers");
    }
}

void testQuestObjectiveCallbacksAndRepeatReset() {
    win::Quest::Quest quest("repeatable", "Repeatable");
    int completionCalls = 0;
    win::Quest::QuestObjective required;
    required.id = "required";
    required.type = win::Quest::ObjectiveType::Collect;
    required.target = "item";
    required.required = 1;
    required.onComplete = [&] { ++completionCalls; };
    quest.addObjective(required);

    win::Quest::QuestObjective optional;
    optional.id = "optional";
    optional.required = 1;
    optional.timeLimit = 5.f;
    optional.current = 1;
    optional.timeRemaining = 2.f;
    quest.addOptionalObjective(optional);

    quest.updateObjectiveByTarget("item", 1);
    quest.updateObjectiveByTarget("item", 1);
    check(completionCalls == 1,
          "quest objective completion callbacks should fire only on the incomplete-to-complete transition");

    quest.completeObjective(0);
    check(completionCalls == 1,
          "completing an already complete quest objective should not dispatch completion twice");
    quest.reset();
    const auto* resetOptional = quest.getObjective("optional");
    check(resetOptional && resetOptional->current == 0 &&
              resetOptional->timeRemaining == resetOptional->timeLimit,
          "quest reset should reset optional objective progress and timers for repeat play");
}

void testGameLobbyJsonEscapingRoundTrip() {
    win::Network::GameLobby lobby;
    lobby.lobbyId = "lobby\\id";
    lobby.name = "Lobby \"A\"";
    lobby.ownerId = "player\none";
    lobby.maxPlayers = 4;
    lobby.currentPlayers = 2;
    const auto parsed = win::Network::GameLobby::fromJson(lobby.toJson());
    check(parsed.lobbyId == lobby.lobbyId && parsed.name == lobby.name &&
              parsed.ownerId == lobby.ownerId && parsed.maxPlayers == lobby.maxPlayers &&
              parsed.currentPlayers == lobby.currentPlayers,
          "GameLobby JSON helpers should round-trip strings containing quotes, slashes, and control characters");
    const auto malformed = win::Network::GameLobby::fromJson(
        R"({"name":false,"maxPlayers":18446744073709551615})");
    check(malformed.name.empty() && malformed.maxPlayers == 4,
          "GameLobby JSON parsing should ignore fields with incompatible or out-of-range types");
}

void testPeerToPeerRejectsUnresolvableHost() {
    win::Network::PeerToPeerLocal peer;
    std::string reportedError;
    peer.onError([&](const std::string& error) { reportedError = error; });

    check(!peer.join(""),
          "PeerToPeerLocal should reject an empty host address instead of connecting to localhost");
    check(reportedError.find("Invalid host address") != std::string::npos &&
              !peer.isRunning(),
          "PeerToPeerLocal should report invalid host addresses without starting its receive thread");
}

void testGGPOCallbacksAreIsolatedBetweenSessions() {
    win::Network::GGPOIntegration first;
    win::Network::GGPOIntegration second;
    CallbackRoutingGame firstGame(0x31);
    CallbackRoutingGame secondGame(0x72);

    check(win::Network::GGPOIntegrationTestAccess::attach(first, &firstGame) &&
              win::Network::GGPOIntegrationTestAccess::attach(second, &secondGame),
          "independent GGPO callback slots should be available for multiple sessions");
    auto& firstCallbacks = win::Network::GGPOIntegrationTestAccess::callbacks(first);
    auto& secondCallbacks = win::Network::GGPOIntegrationTestAccess::callbacks(second);

    check(firstCallbacks.begin_game("first") && secondCallbacks.begin_game("second") &&
              firstGame.beginCalls == 1 && secondGame.beginCalls == 1,
          "GGPO begin callbacks should be routed to their owning game instances");
    check(firstCallbacks.advance_frame(0) && secondCallbacks.advance_frame(0) &&
              firstGame.advanceCalls == 1 && secondGame.advanceCalls == 1 &&
              first.getCurrentFrame() == 1 && second.getCurrentFrame() == 1,
          "GGPO frame callbacks should update only their owning session");

    GGPOEvent event{};
    event.code = GGPO_EVENTCODE_RUNNING;
    check(firstCallbacks.on_event(&event) && secondCallbacks.on_event(&event) &&
              firstGame.eventCalls == 1 && secondGame.eventCalls == 1,
          "GGPO event callbacks should be routed to their owning game instances");

    unsigned char* firstState = nullptr;
    unsigned char* secondState = nullptr;
    int firstLength = 0;
    int secondLength = 0;
    int firstChecksum = 0;
    int secondChecksum = 0;
    check(firstCallbacks.save_game_state(&firstState, &firstLength, &firstChecksum, 0) &&
              secondCallbacks.save_game_state(&secondState, &secondLength, &secondChecksum, 0) &&
              firstLength == 1 && secondLength == 1 &&
              firstState[0] == firstGame.marker && secondState[0] == secondGame.marker,
          "GGPO state callbacks should use the owning game's save implementation");
    firstCallbacks.free_buffer(firstState);
    secondCallbacks.free_buffer(secondState);
}

void testTurnManagerStopsAfterRoundStartCallbackEndsCombat() {
    win::Flow::TurnManager turns;
    turns.addActor({"player", 0, 10.f});
    turns.addActor({"enemy", 1, 5.f});
    int turnStarts = 0;
    turns.setOnRoundStart([&](int) { turns.end(); });
    turns.setOnTurnStart([&](const win::Flow::TurnManager::Actor&, int) { ++turnStarts; });

    turns.start();
    check(!turns.isActive() && turnStarts == 0,
          "TurnManager should not begin a turn after its round-start callback ends combat");
}

void testGameClockIgnoresNonFiniteTimeInputs() {
    win::Flow::GameClock clock;
    const float initialHour = clock.hour();
    clock.setTimeScale(std::numeric_limits<float>::infinity());
    clock.update(1.f);
    check(clock.hour() == initialHour,
          "GameClock should ignore a non-finite time scale instead of entering a non-advancing loop");
}

void testLoggerCallbacksCanRemoveCallbacksReentrantly() {
    win::Logger& logger = win::Logger::get();
    logger.removeCallbacks();
    std::promise<void> callbackFinished;
    std::future<void> finished = callbackFinished.get_future();
    std::atomic<bool> signaled{false};
    logger.addCallback([&](const win::LogEntry&) {
        logger.removeCallbacks();
        if (!signaled.exchange(true)) callbackFinished.set_value();
    });

    logger.info("Logger callback reentrancy regression");
    check(finished.wait_for(std::chrono::seconds(3)) == std::future_status::ready,
          "Logger callbacks should be able to remove callbacks without deadlocking the worker");
    logger.removeCallbacks();
}

void testSaveManagerReportsMissingBackupFailure() {
    const auto path = std::filesystem::temp_directory_path() /
        ("winengine-missing-backup-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
    win::SaveManager saves(path.string());
    check(!saves.createBackup(),
          "SaveManager should report backup failure when the requested save file does not exist");
}

void testThreadSafeObjectPoolCallbacksCanReenter() {
    auto completed = std::make_shared<std::promise<bool>>();
    std::future<bool> result = completed->get_future();
    std::thread worker([completed] {
        win::PoolOptions<int> options;
        options.initialSize = 1;
        options.maxSize = 1;
        options.growthPolicy = win::GrowthPolicy::None;
        options.threadSafe = true;
        win::ObjectPool<int> pool(options);
        bool resetReentered = false;
        bool acquireReentered = false;
        bool releaseReentered = false;
        bool iterationReentered = false;
        bool findPredicateReentered = false;
        bool releasePredicateReentered = false;
        pool.setOnReset([&](int&) { resetReentered = pool.getStats().capacity == 1; });
        pool.setOnAcquire([&](int&) { acquireReentered = pool.getStats().activeCount == 1; });
        pool.setOnRelease([&](int&) { releaseReentered = pool.getStats().activeCount == 0; });

        int* object = pool.acquire();
        bool findWorked = object && pool.find([&](int&) {
            findPredicateReentered = pool.getStats().activeCount == 1;
            return true;
        }) == object;
        pool.releaseIf([&](int&) {
            releasePredicateReentered = pool.getStats().activeCount == 1;
            return false;
        });
        pool.forEach([&](int& value) {
            iterationReentered = pool.getStats().activeCount == 1;
            pool.release(&value);
            pool.shrinkToFit();
            value = 7;
        });
        const bool pinPreventedShrink = pool.getCapacity() == 1;
        object = pool.acquire();
        if (object) pool.release(object);
        completed->set_value(object && findWorked && resetReentered && acquireReentered &&
                             releaseReentered && iterationReentered &&
                             findPredicateReentered && releasePredicateReentered &&
                             pinPreventedShrink);
    });

    if (result.wait_for(std::chrono::seconds(3)) != std::future_status::ready) {
        worker.detach();
        throw std::runtime_error(
            "Thread-safe ObjectPool callbacks deadlocked when reentering the pool");
    }
    worker.join();
    check(result.get(),
          "Thread-safe ObjectPool callbacks should run outside the pool mutex");
}

void testFixedTimestepRejectsInvalidStepsAndDefersReentrantCallbacks() {
    win::FixedTimestep timestep(0.f, -1.f);
    check(timestep.getFixedDt() > 0.f && timestep.getMaxAccumulator() > 0.f,
          "FixedTimestep should keep valid defaults when constructed with non-positive limits");
    const float validStep = timestep.getFixedDt();
    timestep.setFixedDt(std::numeric_limits<float>::quiet_NaN());
    check(timestep.getFixedDt() == validStep,
          "FixedTimestep should ignore a non-finite fixed-step update");

    int fixedUpdates = 0;
    timestep.update(0.02f, [&](float) { ++fixedUpdates; });
    check(fixedUpdates > 0,
          "FixedTimestep should continue stepping after rejecting an invalid configured step");

    win::FixedTimestep pending(0.1f, 1.f);
    int pendingCalls = 0;
    pending.addPendingUpdate([&](float) {
        ++pendingCalls;
        pending.addPendingUpdate([&](float) { ++pendingCalls; });
    });
    pending.update(0.f, [](float) {});
    check(pendingCalls == 1,
          "A pending update added from a callback should be deferred to the next update batch");
    pending.update(0.f, [](float) {});
    check(pendingCalls == 2,
          "Deferred pending updates should run on the next update batch");
}

void testParticleSystemRejectsNonFiniteTimingInputs() {
    win::Effects::ParticleSystem particles;
    const float infinity = std::numeric_limits<float>::infinity();
    const float notANumber = std::numeric_limits<float>::quiet_NaN();
    particles.setTimeScale(notANumber);
    particles.setResolutionScale(infinity);
    check(particles.getTimeScale() == 1.f && particles.getResolutionScale() == 1.f,
          "ParticleSystem should ignore non-finite scale settings");

    particles.addEmitter("invalid-rate");
    particles.getEmitter("invalid-rate").config.emissionRate = infinity;
    particles.update(0.1f);
    particles.update(infinity);
    check(particles.getParticleCount("invalid-rate") == 0,
          "ParticleSystem should avoid emission loops and particle updates for non-finite inputs");
}

void testPathfinderRejectsInvalidConfiguration() {
    win::Pathfinder pathfinder;
    win::NavMeshConfig invalid;
    invalid.cellSize = 0.f;
    check(!pathfinder.init(invalid),
          "Pathfinder should reject a zero cell size before creating a navmesh");

    invalid = win::NavMeshConfig{};
    invalid.agentHeight = std::numeric_limits<float>::infinity();
    check(!pathfinder.init(invalid),
          "Pathfinder should reject non-finite navmesh configuration values");
}

void testAchievementDeserializationPreservesStateOnFailure() {
    win::Achievement::Achievement achievement =
        win::Achievement::AchievementPresets::createKillAchievement("slime", 5);
    const nlohmann::json original = achievement.toJson();

    nlohmann::json malformed = original;
    malformed["conditions"] = nlohmann::json::array({"invalid condition"});
    check(!achievement.loadFromJson(malformed) && achievement.toJson() == original,
          "Failed achievement loads should not partially replace definition state");

    nlohmann::json malformedState = original;
    malformedState["state"] = static_cast<int>(win::Achievement::AchievementState::Unlocked);
    malformedState["progress"] = "invalid progress";
    achievement.restoreState(malformedState);
    check(achievement.toJson() == original,
          "Failed achievement state restoration should leave progress and state unchanged");
}

void testSensoryCallbacksCanReenterTheirOwners() {
    win::AI::SensoryAgent agent("reentrant-agent");
    bool stateCallbackReentered = false;
    bool perceptionCallbackReentered = false;
    agent.onStateChange([&](const std::string& name, float value) {
        stateCallbackReentered = agent.getInternalState(name) == value;
    });
    agent.setInternalState("focus", 0.75f);
    agent.onPerception([&](const win::AI::Perception& perception) {
        perceptionCallbackReentered =
            agent.getPerception(perception.stimulusId) != nullptr;
    });
    win::AI::Perception perception;
    perception.stimulusId = "target";
    agent.addPerception(perception);
    check(stateCallbackReentered && perceptionCallbackReentered,
          "SensoryAgent callbacks should be able to query the agent without deadlocking");

    win::AI::SensorySystem sensory;
    bool addedCallbackReentered = false;
    bool expiredCallbackReentered = false;
    bool removedCallbackReentered = false;
    sensory.onStimulusAdded([&](const std::string&, const sf::Vector2f&) {
        addedCallbackReentered = sensory.getStimulusCount() == 1;
    });
    sensory.onStimulusRemoved([&](const std::string&) {
        removedCallbackReentered = sensory.getStimulusCount() == 0;
    });
    win::AI::Stimulus stimulus("short-lived", win::AI::SenseType::Hearing, {});
    stimulus.lifetime = 0.f;
    stimulus.onExpire = [&](win::AI::Stimulus&) {
        expiredCallbackReentered = sensory.getStimulusCount() == 0;
    };
    sensory.addStimulus(stimulus);
    sensory.update(0.f);
    check(addedCallbackReentered && expiredCallbackReentered && removedCallbackReentered,
          "SensorySystem stimulus callbacks should run after releasing the system mutex");

    win::AI::SensorySystem agentMappings;
    win::Entity previousEntity;
    previousEntity.setTag("previous-entity");
    agentMappings.addAgent("mapped-agent", previousEntity);
    agentMappings.addAgent("mapped-agent");
    check(agentMappings.getAgentByEntity("previous-entity") == nullptr,
          "Replacing a sensory agent should remove its previous entity mapping");

    win::AI::SensorySystem serializedSensory;
    win::Entity serializedEntity;
    serializedEntity.setTag("serialized-entity");
    serializedSensory.addAgent("serialized-agent", serializedEntity);
    serializedSensory.addStimulus(
        win::AI::Stimulus("serialized-stimulus", win::AI::SenseType::Hearing, {}));
    const nlohmann::json sensorySnapshot = serializedSensory.toJson();
    check(serializedSensory.fromJson(sensorySnapshot),
          "SensorySystem should load a valid serialized snapshot");
    check(serializedSensory.getStimulusCount() == 1 &&
              serializedSensory.getAgentByEntity("serialized-entity") != nullptr,
          "SensorySystem should restore stimuli and entity-to-agent mappings");
    check(serializedSensory.fromJson(sensorySnapshot) &&
              serializedSensory.getStimulusCount() == 1,
          "Loading the same SensorySystem snapshot twice should replace, not duplicate, state");

    nlohmann::json invalidSnapshot = sensorySnapshot;
    invalidSnapshot["stimuli"][0]["properties"]["invalid"] = "not-a-number";
    check(!serializedSensory.fromJson(invalidSnapshot) &&
              serializedSensory.getStimulusCount() == 1 &&
              serializedSensory.getAgentByEntity("serialized-entity") != nullptr,
          "Malformed SensorySystem snapshots should not partially replace current state");

    win::AI::SensorySystem exceptionSafeUpdate;
    win::AI::SensoryAgent* recoveredAgent = exceptionSafeUpdate.addAgent("recovered-agent");
    exceptionSafeUpdate.addStimulus(
        win::AI::Stimulus("recovered-stimulus", win::AI::SenseType::Vision, {10.f, 0.f}));
    exceptionSafeUpdate.setLineOfSightCallback(
        [](const sf::Vector2f&, const sf::Vector2f&) -> bool {
            throw std::runtime_error("intentional line-of-sight failure");
        });
    bool updateExceptionObserved = false;
    try {
        exceptionSafeUpdate.updateNow();
    } catch (const std::runtime_error&) {
        updateExceptionObserved = true;
    }
    exceptionSafeUpdate.setLineOfSightCallback(
        [](const sf::Vector2f&, const sf::Vector2f&) { return true; });
    exceptionSafeUpdate.updateNow();
    check(updateExceptionObserved &&
              recoveredAgent->getPerception("recovered-stimulus") != nullptr,
          "SensorySystem update guard should reset after callback exceptions");

    win::AI::SensoryAgent restoredAgent("restored-agent");
    const nlohmann::json agentSnapshot = restoredAgent.toJson();
    win::AI::Perception oldPerception;
    oldPerception.stimulusId = "old";
    restoredAgent.addPerception(oldPerception);
    check(restoredAgent.fromJson(agentSnapshot) && restoredAgent.getPerceptions().empty(),
          "SensoryAgent deserialization should replace old perceptions with snapshot state");
}

void testGOAPRemoveCurrentGoalIsReentrantSafe() {
    win::AI::GOAPPlanner planner;
    int firstGoalActivations = 0;
    int firstGoalDeactivations = 0;
    int secondGoalActivations = 0;
    int secondGoalDeactivations = 0;
    bool callbacksReentered = true;

    win::AI::GOAPGoal firstGoal = planner.createGoal("first", "First goal", 1);
    firstGoal.addTarget("ready", true);
    firstGoal.activateCallback = [&] {
        ++firstGoalActivations;
        callbacksReentered = callbacksReentered && planner.getGoalCount() == 1;
    };
    firstGoal.deactivateCallback = [&] {
        ++firstGoalDeactivations;
        callbacksReentered = callbacksReentered && planner.getGoalCount() == 2;
    };
    planner.addGoal(firstGoal);
    planner.setBool("ready", false);
    planner.planForGoal("first");
    check(planner.hasActiveGoal() && firstGoalActivations == 1,
          "GOAP planner should activate the selected goal outside its state lock");

    win::AI::GOAPGoal secondGoal = planner.createGoal("second", "Second goal", 2);
    secondGoal.addTarget("ready", true);
    secondGoal.activateCallback = [&] {
        ++secondGoalActivations;
        callbacksReentered = callbacksReentered && planner.getGoalCount() == 2;
    };
    secondGoal.deactivateCallback = [&] {
        ++secondGoalDeactivations;
        callbacksReentered = callbacksReentered && planner.getGoalCount() == 1;
    };
    planner.addGoal(secondGoal);
    planner.plan();
    check(firstGoalDeactivations == 1 && secondGoalActivations == 1,
          "GOAP planning should invoke each goal transition callback once");

    planner.removeGoal("second");
    check(secondGoalDeactivations == 1 && callbacksReentered,
          "GOAP goal callbacks should reenter safely and current-goal removal should avoid stale pointers");
    check(!planner.hasActiveGoal() && planner.getGoalCount() == 1,
          "removing the current GOAP goal should clear the active goal safely");

    {
        win::AI::GOAPPlanner clearPlanner;
        win::AI::GOAPGoal clearGoal = clearPlanner.createGoal("clear", "Clear goal", 1);
        clearGoal.addTarget("ready", true);
        bool clearCallbackReentered = false;
        clearGoal.deactivateCallback = [&] {
            clearCallbackReentered = clearPlanner.getGoalCount() == 0;
        };
        clearPlanner.addGoal(clearGoal);
        clearPlanner.setBool("ready", false);
        clearPlanner.planForGoal("clear");
        clearPlanner.clearGoals();
        check(clearCallbackReentered,
              "GOAP clear callbacks should run after clearing and releasing the state lock");
    }

    {
        win::AI::GOAPPlanner resetPlanner;
        win::AI::GOAPGoal resetGoal = resetPlanner.createGoal("reset", "Reset goal", 1);
        resetGoal.addTarget("ready", true);
        bool resetCallbackReentered = false;
        resetGoal.deactivateCallback = [&] {
            resetCallbackReentered = resetPlanner.getGoalCount() == 1;
        };
        resetPlanner.addGoal(resetGoal);
        resetPlanner.setBool("ready", false);
        resetPlanner.planForGoal("reset");
        resetPlanner.reset();
        check(resetCallbackReentered,
              "GOAP reset callbacks should run after resetting and releasing the state lock");
    }

    {
        win::AI::GOAPPlanner stopPlanner;
        win::AI::GOAPGoal stopGoal = stopPlanner.createGoal("stop", "Stop goal", 1);
        stopGoal.addTarget("ready", true);
        stopPlanner.addGoal(stopGoal);
        stopPlanner.setBool("ready", false);
        win::AI::GOAPActionPtr action =
            stopPlanner.createAction("make-ready", "Make ready");
        action->addEffect("ready", true).setOnAbort([&] {
            callbacksReentered = callbacksReentered && stopPlanner.getGoalCount() == 1;
        });
        stopPlanner.planForGoal("stop");
        check(stopPlanner.hasPlan(), "GOAP should produce a plan for the stop callback fixture");
        stopPlanner.stop();
        check(callbacksReentered && !stopPlanner.hasPlan(),
              "GOAP stop callbacks should run after clearing the plan and releasing the state lock");
    }
}

void testAudioCompletionCallbackCanReenter() {
    win::AudioManager audio;
    check(audio.initialize(), "AudioManager should initialize for callback coverage");

    bool callbackCalled = false;
    audio.setOnAllSoundsStopped([&] {
        check(!audio.isPlaying("missing"),
              "audio completion callbacks should be able to query the manager");
        callbackCalled = true;
    });
    audio.update();
    check(callbackCalled, "AudioManager should notify when no sounds are playing");

    std::vector<float> samples(480 * 2, 0.1f);
    audio.loadSoundFromMemory("music-reentry", samples.data(), 480, 48000, 2);
    bool musicCallbackCalled = false;
    audio.setOnMusicChanged([&](const std::string& name) {
        static_cast<void>(audio.isPlaying(name));
        musicCallbackCalled = true;
    });
    audio.playMusic("music-reentry", 1.f, true);
    check(musicCallbackCalled,
          "music change callbacks should run outside the AudioManager lock");
    audio.loadSoundFromMemory("music-next", samples.data(), 480, 48000, 2);
    audio.playMusic("music-reentry", 1.f, true);
    audio.crossfadeMusic("music-next", 0.f);
    audio.update();
    check(!audio.isPlaying("music-reentry"),
          "zero-duration music crossfades should stop the outgoing track on update");
    audio.shutdown();
}

void testResourceWaitForAsyncIncludesActiveCallbacks() {
    win::ResourceManager resources;
    resources.init();

    std::promise<void> callbackEnteredPromise;
    std::future<void> callbackEntered = callbackEnteredPromise.get_future();
    std::promise<void> releaseCallbackPromise;
    std::shared_future<void> releaseCallback = releaseCallbackPromise.get_future().share();

    win::LoadOptions options;
    options.onComplete = [&] {
        callbackEnteredPromise.set_value();
        releaseCallback.wait();
    };

    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string missingTexture =
        (std::filesystem::temp_directory_path() /
         ("winengine-missing-" + std::to_string(unique) + ".png")).string();
    std::future<bool> loadResult =
        resources.loadTextureAsync("wait-for-async", missingTexture, options);
    callbackEntered.wait();

    std::promise<void> waitStartedPromise;
    std::future<void> waitStarted = waitStartedPromise.get_future();
    std::future<void> waitResult = std::async(std::launch::async, [&] {
        waitStartedPromise.set_value();
        resources.waitForAsync();
    });
    waitStarted.wait();
    const bool waitedForCallback =
        waitResult.wait_for(std::chrono::milliseconds(50)) == std::future_status::timeout;

    releaseCallbackPromise.set_value();
    waitResult.get();
    const bool loaded = loadResult.get();
    resources.shutdown();

    check(waitedForCallback,
          "waitForAsync should include work already dequeued and still in its callback");
    check(!loaded, "the asynchronous fixture should fail to load its missing texture");
}

void testResourceCallbacksCanReenterManager() {
    win::ResourceManager resources;
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path();
    const auto validPath = directory / ("winengine-resource-valid-" + std::to_string(unique) + ".json");
    const auto invalidPath = directory / ("winengine-resource-invalid-" + std::to_string(unique) + ".json");
    {
        std::ofstream valid(validPath);
        valid << R"({"ready":true})";
        std::ofstream invalid(invalidPath);
        invalid << "{ invalid json";
    }

    bool loadCallbackReentered = false;
    bool errorCallbackReentered = false;
    bool unloadCallbackReentered = false;
    bool pendingCallbackReentered = false;
    resources.onLoad([&](const std::string& name, win::ResourceType type) {
        if (name == "resource-reentry" && type == win::ResourceType::JSON) {
            loadCallbackReentered = resources.hasJSON(name);
        }
        if (name == "pending-first" && type == win::ResourceType::JSON) {
            resources.registerJSON("pending-second", validPath.string());
            pendingCallbackReentered = true;
        }
    });
    resources.onError([&](const std::string&, const std::string&) {
        errorCallbackReentered = resources.getResourceCount() == 1;
    });
    resources.onUnload([&](const std::string& name, win::ResourceType type) {
        if (name == "resource-reentry" && type == win::ResourceType::JSON) {
            unloadCallbackReentered = !resources.hasJSON(name);
        }
    });

    check(resources.loadJSON("resource-reentry", validPath.string()),
          "ResourceManager should load valid JSON before notifying listeners");
    check(loadCallbackReentered,
          "ResourceManager load callbacks should run outside its lock after storing the resource");
    check(!resources.loadJSON("resource-invalid", invalidPath.string()),
          "ResourceManager should reject malformed JSON");
    check(errorCallbackReentered,
          "ResourceManager error callbacks should run outside its lock");
    resources.unload("resource-reentry");
    check(unloadCallbackReentered,
          "ResourceManager unload callbacks should run outside its lock after removal");
    resources.registerJSON("pending-first", validPath.string());
    check(resources.loadAllPending() == 1 && pendingCallbackReentered &&
              resources.getTotalPendingCount() == 2,
          "pending resource callbacks should be able to register more resources without deadlocking");
    check(resources.loadAllPending() == 1 && resources.hasJSON("pending-second"),
          "resources registered by callbacks should load in the following pending batch");
    std::filesystem::remove(validPath);
    std::filesystem::remove(invalidPath);
}

void testCollisionSystemEntityContactsAndStepOwnership() {
    win::Physics::CollisionSystem collisionSystem;
    collisionSystem.init(sf::FloatRect({-100.f, -100.f}, {200.f, 200.f}));

    win::EntityManager entities;
    win::Entity& first = entities.createEntity("first");
    win::Entity& second = entities.createEntity("second");
    first.setCollisionBox({32.f, 32.f});
    second.setCollisionBox({32.f, 32.f});
    second.setPosition({8.f, 0.f});

    int firstEnters = 0;
    int secondEnters = 0;
    int firstExits = 0;
    int secondExits = 0;
    first.setOnCollisionEnter([&](win::Entity&) { ++firstEnters; });
    second.setOnCollisionEnter([&](win::Entity&) { ++secondEnters; });
    first.setOnCollisionExit([&](win::Entity&) { ++firstExits; });
    second.setOnCollisionExit([&](win::Entity&) { ++secondExits; });

    check(entities.setPhysicsBackend(win::Physics::PhysicsBackend::CollisionSystem,
                                     nullptr, &collisionSystem),
          "EntityManager should claim the selected CollisionSystem backend");
    win::EntityManager competingManager;
    check(!competingManager.setPhysicsBackend(
              win::Physics::PhysicsBackend::CollisionSystem, nullptr, &collisionSystem),
          "a CollisionSystem backend must not be claimed by two EntityManagers");
    check(entities.stepPhysics(1.f / 60.f), "CollisionSystem backend should step");
    check(firstEnters == 1 && secondEnters == 1,
          "CollisionSystem contacts should invoke both Entity enter callbacks");

    first.setVelocity({10.f, 0.f});
    const sf::Vector2f beforeDirectStep = first.getPosition();
    collisionSystem.update(0.1f);
    check(first.getPosition() == beforeDirectStep,
          "a directly requested CollisionSystem update must not bypass EntityManager ownership");
    check(entities.stepPhysics(0.1f), "EntityManager should retain CollisionSystem step ownership");
    check(first.getPosition().x > beforeDirectStep.x,
          "EntityManager-owned CollisionSystem stepping should move the bound Entity");

    second.setPosition({100.f, 0.f});
    check(entities.stepPhysics(1.f / 60.f), "CollisionSystem should process contact exit");
    check(firstExits == 1 && secondExits == 1,
          "CollisionSystem contacts should invoke both Entity exit callbacks");
    check(!entities.stepPhysics(0.f), "a zero timestep must not report a physics step");
}

void testWorldPhysicsEntityContactsAndStepOwnership() {
    win::Physics::WorldPhysics world;
    world.init(0.f, 0.f);

    win::EntityManager entities;
    win::Entity& first = entities.createEntity("first");
    win::Entity& second = entities.createEntity("second");
    first.setCollisionBox({32.f, 32.f});
    second.setCollisionBox({32.f, 32.f});
    second.setPosition({8.f, 0.f});

    int firstEnters = 0;
    int secondEnters = 0;
    int firstExits = 0;
    int secondExits = 0;
    first.setOnCollisionEnter([&](win::Entity&) { ++firstEnters; });
    second.setOnCollisionEnter([&](win::Entity&) { ++secondEnters; });
    first.setOnCollisionExit([&](win::Entity&) { ++firstExits; });
    second.setOnCollisionExit([&](win::Entity&) { ++secondExits; });

    check(entities.setPhysicsBackend(win::Physics::PhysicsBackend::WorldPhysics, &world),
          "EntityManager should claim the selected WorldPhysics backend");
    win::EntityManager competingManager;
    check(!competingManager.setPhysicsBackend(win::Physics::PhysicsBackend::WorldPhysics, &world),
          "a WorldPhysics backend must not be claimed by two EntityManagers");
    check(entities.stepPhysics(1.f / 60.f), "WorldPhysics backend should step");
    check(firstEnters == 1 && secondEnters == 1,
          "WorldPhysics contacts should invoke both Entity enter callbacks");

    second.setActive(false);
    first.setVelocity({10.f, 0.f});
    const sf::Vector2f beforeDirectStep = first.getPosition();
    world.step(0.1f);
    check(first.getPosition() == beforeDirectStep,
          "a directly requested WorldPhysics step must not bypass EntityManager ownership");
    check(entities.stepPhysics(0.1f), "EntityManager should retain WorldPhysics step ownership");
    check(first.getPosition().x > beforeDirectStep.x,
          "EntityManager-owned WorldPhysics stepping should move the bound Entity");
    check(firstExits == 1 && secondExits == 1,
          "WorldPhysics end events should invoke both Entity exit callbacks after deactivation");
}

void testCollisionSystemPushOutKeepsEntityTransformCoherent() {
    win::Physics::CollisionSystem collisionSystem;
    collisionSystem.init(sf::FloatRect({-100.f, -100.f}, {200.f, 200.f}));
    collisionSystem.setResolveCollisions(true);
    collisionSystem.addBox("wall", {10.f, 60.f}, {0.f, 0.f},
                           win::Physics::BodyType::Static);

    win::EntityManager entities;
    win::Entity& entity = entities.createEntity("mover");
    entity.setPosition({6.f, 0.f});
    entity.setScale({2.f, 1.f});
    entity.setFlipX(true);
    entity.setRotation(90.f);
    entity.setCollisionBox({20.f, 20.f}, {2.f, 0.f});
    const sf::Vector2f initialPosition = entity.getPosition();
    check(entities.setPhysicsBackend(win::Physics::PhysicsBackend::CollisionSystem,
                                     nullptr, &collisionSystem),
          "Entity should bind to CollisionSystem before push-out resolution");
    check(entities.stepPhysics(1.f / 60.f), "CollisionSystem should resolve the overlap");

    const auto* collider =
        collisionSystem.getCollider(entity.getCollisionSystemColliderTag());
    check(collider != nullptr, "bound Entity should retain its CollisionSystem collider");
    check(entity.getPosition() != initialPosition,
          "push-out resolution should move the Entity transform with its collider");
    check(std::abs(collider->shape.offset.x - (entity.getPosition().x)) < 0.05f &&
              std::abs(collider->shape.offset.y - (entity.getPosition().y - 4.f)) < 0.05f,
          "scaled, flipped, rotated collision offset should remain coherent after push-out");
}

void testEntityManagerKeepsMapLoaderOnSelectedBackend() {
    win::Physics::CollisionSystem collisionSystem;
    collisionSystem.init(sf::FloatRect({-100.f, -100.f}, {200.f, 200.f}));
    win::Physics::WorldPhysics world;
    world.init(0.f, 0.f);
    win::EntityManager entities;
    win::MapLoader mapLoader;

    check(entities.setPhysicsBackend(win::Physics::PhysicsBackend::WorldPhysics, &world),
          "EntityManager should select WorldPhysics for map registration");
    check(entities.configureMapLoader(mapLoader),
          "EntityManager should configure MapLoader to use its selected backend");

    win::CollisionData collision;
    collision.shape = win::CollisionShape::Box;
    collision.bounds = sf::FloatRect({0.f, 0.f}, {16.f, 16.f});
    collision.tag = "map-wall";
    mapLoader.addCustomCollision(collision);
    check(world.getBodyCount() == 1 && collisionSystem.getColliderCount() == 0,
          "MapLoader should register map collision data only in the selected backend");

    check(entities.setPhysicsBackend(win::Physics::PhysicsBackend::CollisionSystem,
                                     nullptr, &collisionSystem),
          "EntityManager should switch to CollisionSystem");
    check(entities.configureMapLoader(mapLoader),
          "MapLoader should follow the EntityManager backend switch");
    check(world.getBodyCount() == 0 && collisionSystem.getColliderCount() == 1,
          "MapLoader backend changes should remove old registrations before adding new ones");
}

} // namespace

int main() {
    testSceneManagerRestoresUpdateStateAfterException();
    testEventBusFilters();
    testEventBusOnceSubscriptionIsReentrancySafe();
    testGOAPPlanningCallbacksCanReenter();
    testGOAPAsyncPlanningRejectsStaleWorldState();
    testAIManagerDefersRemovalDuringUpdateAndRecoversFromExceptions();
    testLuaAIAndEventBusBindings();
    testAudioResourceLoadFailure();
    testTickTimerRejectsNonPositiveIntervals();
    testQuestObjectiveCallbacksAndRepeatReset();
    testGameLobbyJsonEscapingRoundTrip();
    testPeerToPeerRejectsUnresolvableHost();
    testGGPOCallbacksAreIsolatedBetweenSessions();
    testTurnManagerStopsAfterRoundStartCallbackEndsCombat();
    testGameClockIgnoresNonFiniteTimeInputs();
    testLoggerCallbacksCanRemoveCallbacksReentrantly();
    testSaveManagerReportsMissingBackupFailure();
    testThreadSafeObjectPoolCallbacksCanReenter();
    testFixedTimestepRejectsInvalidStepsAndDefersReentrantCallbacks();
    testParticleSystemRejectsNonFiniteTimingInputs();
    testPathfinderRejectsInvalidConfiguration();
    testAchievementDeserializationPreservesStateOnFailure();
    testSensoryCallbacksCanReenterTheirOwners();
    testGOAPRemoveCurrentGoalIsReentrantSafe();
    testAudioCompletionCallbackCanReenter();
    testResourceWaitForAsyncIncludesActiveCallbacks();
    testResourceCallbacksCanReenterManager();
    testCollisionSystemEntityContactsAndStepOwnership();
    testWorldPhysicsEntityContactsAndStepOwnership();
    testCollisionSystemPushOutKeepsEntityTransformCoherent();
    testEntityManagerKeepsMapLoaderOnSelectedBackend();
    return 0;
}
