#pragma once
#include <win/Gameplay/Fighting/Types.hpp>
#include <win/Animation/AnimationSystem.hpp>
#include <win/Audio/AudioManager.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Effects/ParticleSystem.hpp>
#include <win/Utils/EventBus.hpp>
#include <memory>
#include <unordered_set>

namespace win {
namespace Fighting {
// =========================================================
// FIGHTER COMPONENT (Ã  attacher Ã  Entity)
// =========================================================

class FighterComponent {
private:
    Entity* m_entity = nullptr;
    CharacterData m_data;
    std::unordered_map<std::string, MoveData> m_moves;
    MoveData* m_currentMove = nullptr;
    int m_currentFrame = 0;
    FighterState m_state = FighterState::Idle;
    FighterStats m_stats;
    std::string m_facing = "right";

    AnimationSystem* m_animSystem = nullptr;
    std::string m_currentAnimationId;
    float m_animationTimer = 0.f;

    int m_hitstunTimer = 0;
    int m_blockstunTimer = 0;
    int m_invincibleTimer = 0;
    int m_armorTimer = 0;
    int m_superFreezeTimer = 0;
    float m_groundY = 0.f;
    bool m_groundYInitialized = false;
    bool m_currentMoveHit = false;
    std::vector<std::string> m_hitboxesConnected;   // une hitbox ne touche qu'une fois par coup
    float m_frameAccumulator = 0.f;
    float m_unitScale = 60.f;          // stats en px/frame ; Entity travaille en px/s
    bool m_integratePosition = false;  // false : Entity intègre lui-même la vitesse
    bool m_facingLocked = false;       // true : orientation gérée par le FightingGameManager
    bool m_isDead = false;
    static constexpr float kFrameTime = 1.f / 60.f;

    struct ComboHitEntry {
        int damage;
        std::string moveId;
        int frameHit;
        bool wasCounter;
    };
    std::vector<ComboHitEntry> m_comboHits;
    int m_comboTimer = 0;
    int m_comboResetFrames = 90;

    win::Effects::ParticleSystem* m_particles = nullptr;
    win::AudioManager* m_audio = nullptr;
    win::TimerManager* m_timer = nullptr;
    win::EventBus* m_eventBus = nullptr;

    std::function<void(FighterComponent&, const HitResult&)> m_onHitDealt;
    std::function<void(FighterComponent&, const HitResult&)> m_onHitReceived;
    std::function<void(FighterComponent&)> m_onDeath;
    std::function<void(FighterComponent&, int)> m_onMeterChanged;
    std::function<void(FighterComponent&, FighterState, FighterState)> m_onStateChanged;

    void updateMove();
    void updateTimers();
    void updateMovement(float dt);
    void updateComboTimer();
    void updateAnimation();
    void stepFrame();
    void die();
    void interruptMove();
    void walk(int dir);
    void dash(bool forward);
    bool canBlockNow() const;
    void playSound(const std::string& soundId);
    void spawnEffect(const std::string& effectId, const sf::Vector2f& position);

public:
    FighterComponent();
    ~FighterComponent() = default;

    bool loadCharacter(const std::string& filePath);
    bool loadCharacterFromData(const CharacterData& data);
    const CharacterData& getCharacterData() const { return m_data; }

    void setEntity(Entity& entity) { m_entity = &entity; }
    Entity* getEntity() const { return m_entity; }
    void setAnimationSystem(AnimationSystem& animSystem) { m_animSystem = &animSystem; }
    void setParticleSystem(win::Effects::ParticleSystem& ps) { m_particles = &ps; }
    void setAudioManager(win::AudioManager& audio) { m_audio = &audio; }
    void setTimerManager(win::TimerManager& timer) { m_timer = &timer; }
    void setEventBus(win::EventBus& bus) { m_eventBus = &bus; }

    void addMove(const MoveData& move);
    bool hasMove(const std::string& id) const;
    MoveData* getMove(const std::string& id);
    void executeMove(const std::string& moveId);
    void cancelMove(const std::string& moveId);
    bool canCancelTo(const std::string& moveId) const;

    HitResult checkHit(FighterComponent& target);                  // détection seule (consomme la hitbox)
    void applyHit(FighterComponent& target, HitResult& result);    // dégâts, stun, recul, jauges, combo, callbacks
    HitResult attack(FighterComponent& target);                    // checkHit + applyHit
    void applyPushback(const sf::Vector2f& pushback);
    void takeDamage(int damage, int stun, const sf::Vector2f& hitVelocity, MoveProperty properties = MoveProperty::None);
    void blockDamage(int damage, int blockStun);
    void addMeter(int amount);
    void spendMeter(int amount);
    void addSecondaryMeter(int amount);
    void spendSecondaryMeter(int amount);
    void resetCombo();
    void addComboHit(const ComboHitEntry& hit);
    int getScaledDamage(int baseDamage) const;

    void setState(FighterState state);
    FighterState getState() const { return m_state; }
    void setFacing(const std::string& facing);
    void setGroundY(float y) { m_groundY = y; m_groundYInitialized = true; }
    float getGroundY() const { return m_groundY; }
    const std::string& getFacing() const { return m_facing; }
    void setInvincible(int frames);
    void setArmor(int frames);
    void setSuperFreeze(int frames);

    void stopMoving();
    void moveLeft();
    void moveRight();
    void dashForward();
    void dashBackward();
    void jump();
    void superJump();
    void crouch();
    void stand();
    void block(bool enable);

    std::vector<FighterCollider> getActiveHitboxes();
    std::vector<FighterCollider> getActiveHurtboxes();
    sf::FloatRect getPushbox() const;

    int getHealth() const { return m_stats.health; }
    int getMaxHealth() const { return m_stats.maxHealth; }
    float getHealthPercent() const { return (float)m_stats.health / m_stats.maxHealth; }
    int getMeter() const { return m_stats.meter; }
    float getMeterPercent() const { return (float)m_stats.meter / m_stats.maxMeter; }
    int getSecondaryMeter() const { return m_stats.secondaryMeter; }
    int getComboCount() const { return m_stats.comboCount; }
    bool isInHitstun() const { return m_hitstunTimer > 0; }
    bool isInBlockstun() const { return m_blockstunTimer > 0; }
    bool isInvincible() const { return m_invincibleTimer > 0; }
    bool hasArmor() const { return m_armorTimer > 0; }
    bool isAttacking() const { return m_currentMove != nullptr; }
    bool isInSuperFreeze() const { return m_superFreezeTimer > 0; }
    bool isDead() const { return m_isDead; }
    bool isAirborne() const { return m_stats.isAirborne; }
    int getWins() const { return m_stats.wins; }
    void addWin() { m_stats.wins++; }
    void resetWins() { m_stats.wins = 0; }
    void resetForRound(const sf::Vector2f* spawn = nullptr);
    void setUnitScale(float scale) { m_unitScale = scale; }
    void setIntegratePosition(bool enable) { m_integratePosition = enable; }
    void setFacingLocked(bool locked) { m_facingLocked = locked; }
    bool isFacingLocked() const { return m_facingLocked; }

    int getCustomStat(const std::string& key) const;
    void setCustomStat(const std::string& key, int value);
    float getCustomFloat(const std::string& key) const;
    void setCustomFloat(const std::string& key, float value);

    void setOnHitDealt(std::function<void(FighterComponent&, const HitResult&)> cb) { m_onHitDealt = cb; }
    void setOnHitReceived(std::function<void(FighterComponent&, const HitResult&)> cb) { m_onHitReceived = cb; }
    void setOnDeath(std::function<void(FighterComponent&)> cb) { m_onDeath = cb; }
    void setOnMeterChanged(std::function<void(FighterComponent&, int)> cb) { m_onMeterChanged = cb; }
    void setOnStateChanged(std::function<void(FighterComponent&, FighterState, FighterState)> cb) { m_onStateChanged = cb; }

    void update(float dt, bool paused = false);
};

} // namespace Fighting
} // namespace win
