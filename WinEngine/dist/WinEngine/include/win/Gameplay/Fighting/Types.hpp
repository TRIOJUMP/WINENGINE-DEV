#pragma once
#include <SFML/Graphics.hpp>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>

namespace win {
class Entity;
}

namespace win {
namespace Fighting {

// =========================================================
// Ã‰NUMÃ‰RATIONS
// =========================================================

enum class HitboxType {
    Hurtbox, Hitbox, Pushbox, Grabbox, Clashbox, Guardbox, Throwbox, Custom
};

enum class MovePriority {
    VeryLow, Low, Medium, High, VeryHigh, Custom
};

enum class MoveProperty {
    None = 0,
    Low = 1 << 0,
    High = 1 << 1,
    Overhead = 1 << 2,
    Projectile = 1 << 3,
    Armor = 1 << 4,
    Invincible = 1 << 5,
    GuardCrush = 1 << 6,
    WallBounce = 1 << 7,
    GroundBounce = 1 << 8,
    Launcher = 1 << 9,
    Sweep = 1 << 10,
    Cancelable = 1 << 11,
    Custom1 = 1 << 12,
    Custom2 = 1 << 13,
    Custom3 = 1 << 14,
    Custom4 = 1 << 15
};

inline MoveProperty operator|(MoveProperty a, MoveProperty b) {
    return static_cast<MoveProperty>(static_cast<int>(a) | static_cast<int>(b));
}

inline bool operator&(MoveProperty a, MoveProperty b) {
    return (static_cast<int>(a) & static_cast<int>(b)) != 0;
}

enum class FighterState {
    Idle, Moving, Crouching, Jumping, Airborne, Attacking,
    Hitstun, Blockstun, KnockedDown, Grabbed, SuperFreeze,
    Victory, Defeat, Custom1, Custom2, Custom3, Custom4, Custom5
};

enum class InputMotionType {
    None, DirectionSequence, ButtonSequence, Charge, Hold, Tap, DoubleTap, Custom
};

// =========================================================
// STRUCTURES
// =========================================================

struct FighterCollider {
    std::string id;
    HitboxType type = HitboxType::Hurtbox;
    sf::FloatRect bounds;
    sf::Vector2f offset;
    int damage = 0;
    int guardDamage = 0;
    int stun = 10;
    int blockStun = 5;
    float pushback = 10.f;
    sf::Vector2f hitVelocity;
    std::string hitSound;
    std::string hitEffect;
    std::string hitSpark;
    bool active = true;
    int startFrame = 0;
    int endFrame = 999;
    int priority = 0;
    MoveProperty properties = MoveProperty::None;
    std::unordered_map<std::string, std::string> customData;

    nlohmann::json toJson() const;
    static FighterCollider fromJson(const nlohmann::json& j);
};

struct HitResult {
    bool hit = false;
    bool blocked = false;
    bool counter = false;
    bool guardCrush = false;
    bool kill = false;
    int damage = 0;
    int stun = 0;
    int blockStun = 0;
    int meterGain = 0;
    int meterLoss = 0;
    sf::Vector2f pushback;
    sf::Vector2f hitVelocity;
    std::string hitEffect;
    std::string hitSound;
    std::string hitSpark;
    MoveProperty properties = MoveProperty::None;
    std::string moveId;   // coup qui a touché (le coup peut être interrompu entre détection et application)
    std::unordered_map<std::string, std::string> customData;
};

// Forward declaration des types de callback (utilisÃ©s dans MoveData)
// Les std::function avec Entity seront dÃ©finis comme des void* dans le header
// et implÃ©mentÃ©s dans le cpp avec l'include complet de Entity.hpp

struct MoveData {
    std::string id;
    std::string name;
    std::string displayName;
    std::string category;
    int totalFrames = 0;
    int startupFrames = 0;
    int activeFrames = 0;
    int recoveryFrames = 0;
    int stun = 0;
    int blockStun = 0;
    int damage = 0;
    int guardDamage = 0;
    int chipDamage = 0;
    int meterGain = 10;
    int meterCost = 0;
    int healthCost = 0;
    MovePriority priority = MovePriority::Medium;
    MoveProperty properties = MoveProperty::None;
    std::string nextMoveId;
    std::string cancelMoveId;
    std::string superCancelMoveId;
    bool canCancel = true;
    bool canSuperCancel = false;
    bool isAirOnly = false;
    bool isGroundOnly = true;
    int minRange = 0;
    int maxRange = 100;
    float moveSpeed = 0.f;
    sf::Vector2f moveOffset;
    std::string animationId;
    float animationSpeed = 1.f;

    std::string startSound;
    std::string hitSound;
    std::string blockSound;
    std::string whiffSound;
    std::string endSound;

    std::string startEffect;
    std::string hitEffect;
    std::string blockEffect;
    std::string endEffect;

    std::vector<FighterCollider> hitboxes;
    std::vector<FighterCollider> hurtboxes;
    std::vector<FighterCollider> pushboxes;

    // Callbacks stockÃ©s comme void* pour Ã©viter les dÃ©pendances
    // Ils seront castÃ©s dans le cpp
    // std::function directement (avant : void* alloues avec "new" et jamais liberes -> fuite
    // a chaque setOnXxx, et copie "superficielle" des pointeurs quand un MoveData etait copie).
    std::function<void(Entity&)> onStart;
    std::function<void(Entity&, Entity&, const HitResult&)> onHit;
    std::function<void(Entity&, Entity&)> onBlock;
    std::function<void(Entity&)> onWhiff;
    std::function<void(Entity&)> onEnd;
    std::function<void(Entity&, float)> onUpdate;

    std::unordered_map<std::string, std::string> customData;
    std::unordered_map<std::string, float> customFloats;
    std::unordered_map<std::string, int> customInts;

    nlohmann::json toJson() const;
    static MoveData fromJson(const nlohmann::json& j);

    // Setters pour les callbacks (implÃ©mentÃ©s dans le cpp)
    void setOnStart(std::function<void(Entity&)> cb);
    void setOnHit(std::function<void(Entity&, Entity&, const HitResult&)> cb);
    void setOnBlock(std::function<void(Entity&, Entity&)> cb);
    void setOnWhiff(std::function<void(Entity&)> cb);
    void setOnEnd(std::function<void(Entity&)> cb);
    void setOnUpdate(std::function<void(Entity&, float)> cb);
};

struct FighterStats {
    int health = 1000;
    int maxHealth = 1000;
    int meter = 0;
    int maxMeter = 300;
    int secondaryMeter = 0;
    int maxSecondaryMeter = 100;
    int meterGainRate = 10;
    int meterLossOnHit = 0;
    int damageMultiplier = 100;
    int defenseMultiplier = 100;
    int stunResistance = 100;
    int currentStun = 0;
    int comboCount = 0;
    int wins = 0;

    float walkSpeed = 3.f;
    float backWalkSpeed = 2.5f;
    float dashSpeed = 8.f;
    float backDashSpeed = 6.f;
    float jumpSpeed = 12.f;
    float superJumpSpeed = 18.f;
    float gravity = 0.8f;
    float pushbackResistance = 1.f;

    int maxAirJumps = 1;
    int airJumpsLeft = 1;
    int maxAirDashes = 1;
    int airDashesLeft = 1;
    bool canAirBlock = false;
    bool canTechRoll = true;

    bool isAirborne = false;
    bool isCrouching = false;
    bool isBlocking = false;

    std::unordered_map<std::string, int> customStats;
    std::unordered_map<std::string, float> customFloats;

    nlohmann::json toJson() const;
    static FighterStats fromJson(const nlohmann::json& j);
};

struct MotionInput {
    InputMotionType type = InputMotionType::None;
    std::vector<int> directions;
    std::vector<int> buttons;
    float maxTime = 0.3f;
    bool requiresCharge = false;
    float chargeTime = 0.5f;
    bool requiresHold = false;
    float holdTime = 0.5f;
    std::string resultMoveId;
    int priority = 0;
    std::string customCondition;

    nlohmann::json toJson() const;
    static MotionInput fromJson(const nlohmann::json& j);
};

// =========================================================
// CHARACTER DATA
// =========================================================

struct CharacterData {
    std::string id;
    std::string name;
    std::string displayName;
    std::string version = "1.0";
    std::string author;
    std::string description;

    std::string spriteSheet;
    std::string portrait;
    std::string icon;
    std::string palette;
    sf::Vector2i spriteSize = {64, 64};
    sf::Vector2f scale = {1.f, 1.f};
    sf::Vector2f origin = {32.f, 64.f};

    std::unordered_map<std::string, std::string> stateAnimations;

    FighterStats stats;
    std::unordered_map<std::string, MoveData> moves;
    std::vector<MotionInput> motions;
    std::unordered_map<std::string, std::string> sounds;
    std::unordered_map<std::string, std::string> effects;

    struct AIConfig {
        bool enabled = false;
        int difficulty = 5;
        float reactionTime = 0.1f;
        std::vector<std::string> preferredMoves;
        std::unordered_map<std::string, int> moveWeights;
    } ai;

    std::unordered_map<std::string, std::string> customData;

    nlohmann::json toJson() const;
    static CharacterData fromJson(const nlohmann::json& j);
    bool saveToFile(const std::string& path) const;
    bool loadFromFile(const std::string& path);
};

} // namespace Fighting
} // namespace win
