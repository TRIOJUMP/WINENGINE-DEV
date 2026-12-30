#pragma once
#include <win/Gameplay/Fighting/FighterComponent.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Utils/EventBus.hpp>
#include <memory>

namespace win {
namespace Fighting {
// =========================================================
// FIGHTING GAME MANAGER
// =========================================================

class FightingGameManager {
private:
    std::unordered_map<std::string, CharacterData> m_characters;
    std::vector<FighterComponent*> m_fighters;
    win::EventBus* m_eventBus = nullptr;
    win::AudioManager* m_audio = nullptr;
    int m_currentRound = 1;
    int m_maxRounds = 3;
    float m_roundTime = 99.f;
    float m_currentRoundTime = 99.f;
    bool m_gameActive = false;
    bool m_roundActive = false;
    std::vector<std::unique_ptr<FighterComponent>> m_owned;   // fighters créés par createFighter()
    float m_roundEndDelay = 2.f;
    float m_intermission = 0.f;
    bool m_pendingGameEnd = false;
    FighterComponent* m_gameWinner = nullptr;
    bool m_stageBounded = false;
    float m_stageLeft = 0.f, m_stageRight = 0.f;
    bool m_hasSpawns = false;
    sf::Vector2f m_spawn[2];

    void finishRound(FighterComponent* winner);
    void advanceAfterRound();
    void updateFacing();
    void separateFighters();
    void resolveHits();
    void checkRoundEnd();

    std::function<void(int, int)> m_onRoundStart;
    std::function<void(FighterComponent&, FighterComponent&)> m_onRoundEnd;
    std::function<void(FighterComponent&)> m_onGameEnd;
    std::function<void(float)> m_onTimerUpdate;

public:
    FightingGameManager();

    void setEventBus(win::EventBus& bus) { m_eventBus = &bus; }
    void setAudioManager(win::AudioManager& audio) { m_audio = &audio; }
    void setRoundEndDelay(float seconds) { m_roundEndDelay = seconds; }
    void setStageBounds(float left, float right) { m_stageBounded = true; m_stageLeft = left; m_stageRight = right; }
    void setSpawnPoints(const sf::Vector2f& p1, const sf::Vector2f& p2) { m_hasSpawns = true; m_spawn[0] = p1; m_spawn[1] = p2; }
    FighterComponent* getGameWinner() const { return m_gameWinner; }
    const std::vector<FighterComponent*>& getFighters() const { return m_fighters; }

    bool registerCharacter(const std::string& id, const std::string& filePath);
    bool registerCharacter(const CharacterData& data);
    CharacterData* getCharacter(const std::string& id);

    FighterComponent* createFighter(const std::string& characterId, Entity& entity);
    void addFighter(FighterComponent* fighter);
    void removeFighter(FighterComponent* fighter);

    void startGame(int maxRounds = 3, float roundTime = 99.f);
    void endGame();
    void startRound();
    void endRound(FighterComponent& winner);
    void endRoundDraw();
    void resetRound();

    void update(float dt);

    int getCurrentRound() const { return m_currentRound; }
    float getRoundTime() const { return m_currentRoundTime; }
    bool isGameActive() const { return m_gameActive; }
    bool isRoundActive() const { return m_roundActive; }

    void setOnRoundStart(std::function<void(int, int)> cb) { m_onRoundStart = cb; }
    void setOnRoundEnd(std::function<void(FighterComponent&, FighterComponent&)> cb) { m_onRoundEnd = cb; }
    void setOnGameEnd(std::function<void(FighterComponent&)> cb) { m_onGameEnd = cb; }
    void setOnTimerUpdate(std::function<void(float)> cb) { m_onTimerUpdate = cb; }
};

} // namespace Fighting
} // namespace win
