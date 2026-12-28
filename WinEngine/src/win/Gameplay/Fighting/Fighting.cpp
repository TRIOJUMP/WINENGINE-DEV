// Fighting.cpp
#include <win/Gameplay/Fighting/Fighting.hpp>
#include <win/Entity/Entity.hpp>
#include <win/Utils/Logger.hpp>
#include <cmath>
#include <fstream>
#include <algorithm>
#include <random>
#include <chrono>

namespace win {
namespace Fighting {

// Dummy font globale - comme dans Weather.cpp
static sf::Font& getDummyFont() {
    static sf::Font font;
    return font;
}

// =========================================================
// IMPLÃ‰MENTATION DES CALLBACKS DE MoveData
// =========================================================

void MoveData::setOnStart(std::function<void(Entity&)> cb) {
    onStart = std::move(cb);
}

void MoveData::setOnHit(std::function<void(Entity&, Entity&, const HitResult&)> cb) {
    onHit = std::move(cb);
}

void MoveData::setOnBlock(std::function<void(Entity&, Entity&)> cb) {
    onBlock = std::move(cb);
}

void MoveData::setOnWhiff(std::function<void(Entity&)> cb) {
    onWhiff = std::move(cb);
}

void MoveData::setOnEnd(std::function<void(Entity&)> cb) {
    onEnd = std::move(cb);
}

void MoveData::setOnUpdate(std::function<void(Entity&, float)> cb) {
    onUpdate = std::move(cb);
}

// =========================================================
// FIGHTER COLLIDER IMPLEMENTATION
// =========================================================

nlohmann::json FighterCollider::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["type"] = static_cast<int>(type);
    j["bounds"] = {{"x", bounds.position.x}, {"y", bounds.position.y}, {"w", bounds.size.x}, {"h", bounds.size.y}};
    j["offset"] = {{"x", offset.x}, {"y", offset.y}};
    j["damage"] = damage;
    j["guardDamage"] = guardDamage;
    j["stun"] = stun;
    j["blockStun"] = blockStun;
    j["pushback"] = pushback;
    j["hitVelocity"] = {{"x", hitVelocity.x}, {"y", hitVelocity.y}};
    j["hitSound"] = hitSound;
    j["hitEffect"] = hitEffect;
    j["hitSpark"] = hitSpark;
    j["startFrame"] = startFrame;
    j["endFrame"] = endFrame;
    j["priority"] = priority;
    j["properties"] = static_cast<int>(properties);
    j["customData"] = customData;
    return j;
}

FighterCollider FighterCollider::fromJson(const nlohmann::json& j) {
    FighterCollider fc;
    fc.id = j.value("id", "");
    fc.type = static_cast<HitboxType>(j.value("type", 0));
    if (j.contains("bounds")) {
        fc.bounds.position.x = j["bounds"].value("x", 0.f);
        fc.bounds.position.y = j["bounds"].value("y", 0.f);
        fc.bounds.size.x = j["bounds"].value("w", 0.f);
        fc.bounds.size.y = j["bounds"].value("h", 0.f);
    }
    if (j.contains("offset")) {
        fc.offset.x = j["offset"].value("x", 0.f);
        fc.offset.y = j["offset"].value("y", 0.f);
    }
    fc.damage = j.value("damage", 0);
    fc.guardDamage = j.value("guardDamage", 0);
    fc.stun = j.value("stun", 10);
    fc.blockStun = j.value("blockStun", 5);
    fc.pushback = j.value("pushback", 10.f);
    if (j.contains("hitVelocity")) {
        fc.hitVelocity.x = j["hitVelocity"].value("x", 0.f);
        fc.hitVelocity.y = j["hitVelocity"].value("y", 0.f);
    }
    fc.hitSound = j.value("hitSound", "");
    fc.hitEffect = j.value("hitEffect", "");
    fc.hitSpark = j.value("hitSpark", "");
    fc.startFrame = j.value("startFrame", 0);
    fc.endFrame = j.value("endFrame", 999);
    fc.priority = j.value("priority", 0);
    fc.properties = static_cast<MoveProperty>(j.value("properties", 0));
    if (j.contains("customData")) {
        for (auto& [key, val] : j["customData"].items()) fc.customData[key] = val.get<std::string>();
    }
    return fc;
}

// =========================================================
// MOVE DATA IMPLEMENTATION
// =========================================================

nlohmann::json MoveData::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["name"] = name;
    j["displayName"] = displayName;
    j["category"] = category;
    j["totalFrames"] = totalFrames;
    j["startupFrames"] = startupFrames;
    j["activeFrames"] = activeFrames;
    j["recoveryFrames"] = recoveryFrames;
    j["stun"] = stun;
    j["blockStun"] = blockStun;
    j["damage"] = damage;
    j["guardDamage"] = guardDamage;
    j["chipDamage"] = chipDamage;
    j["meterGain"] = meterGain;
    j["meterCost"] = meterCost;
    j["priority"] = static_cast<int>(priority);
    j["properties"] = static_cast<int>(properties);
    j["canCancel"] = canCancel;
    j["canSuperCancel"] = canSuperCancel; j["healthCost"] = healthCost; j["nextMoveId"] = nextMoveId;
    j["cancelMoveId"] = cancelMoveId; j["superCancelMoveId"] = superCancelMoveId;
    j["isAirOnly"] = isAirOnly;
    j["isGroundOnly"] = isGroundOnly;
    j["minRange"] = minRange;
    j["maxRange"] = maxRange;
    j["moveSpeed"] = moveSpeed;
    j["moveOffset"] = {{"x", moveOffset.x}, {"y", moveOffset.y}};
    j["animationId"] = animationId;
    j["animationSpeed"] = animationSpeed;
    j["startSound"] = startSound;
    j["hitSound"] = hitSound;
    j["blockSound"] = blockSound;
    j["whiffSound"] = whiffSound;
    j["endSound"] = endSound;
    j["startEffect"] = startEffect;
    j["hitEffect"] = hitEffect;
    j["blockEffect"] = blockEffect;
    j["endEffect"] = endEffect;

    for (const auto& hb : hitboxes) j["hitboxes"].push_back(hb.toJson());
    for (const auto& hb : hurtboxes) j["hurtboxes"].push_back(hb.toJson());
    for (const auto& hb : pushboxes) j["pushboxes"].push_back(hb.toJson());

    j["customData"] = customData;
    j["customFloats"] = customFloats;
    j["customInts"] = customInts;
    return j;
}

MoveData MoveData::fromJson(const nlohmann::json& j) {
    MoveData md;
    md.id = j.value("id", "");
    md.name = j.value("name", "");
    md.displayName = j.value("displayName", "");
    md.category = j.value("category", "");
    md.totalFrames = j.value("totalFrames", 0);
    md.startupFrames = j.value("startupFrames", 0);
    md.activeFrames = j.value("activeFrames", 0);
    md.recoveryFrames = j.value("recoveryFrames", 0);
    md.stun = j.value("stun", 0);
    md.blockStun = j.value("blockStun", 0);
    md.damage = j.value("damage", 0);
    md.guardDamage = j.value("guardDamage", 0);
    md.chipDamage = j.value("chipDamage", 0);
    md.meterGain = j.value("meterGain", 10);
    md.meterCost = j.value("meterCost", 0);
    md.priority = static_cast<MovePriority>(j.value("priority", 0));
    md.properties = static_cast<MoveProperty>(j.value("properties", 0));
    md.canCancel = j.value("canCancel", true);
    md.canSuperCancel = j.value("canSuperCancel", false);
    md.healthCost = j.value("healthCost", 0);
    md.nextMoveId = j.value("nextMoveId", "");
    md.cancelMoveId = j.value("cancelMoveId", "");
    md.superCancelMoveId = j.value("superCancelMoveId", "");
    md.isAirOnly = j.value("isAirOnly", false);
    md.isGroundOnly = j.value("isGroundOnly", true);
    md.minRange = j.value("minRange", 0);
    md.maxRange = j.value("maxRange", 100);
    md.moveSpeed = j.value("moveSpeed", 0.f);
    if (j.contains("moveOffset")) {
        md.moveOffset.x = j["moveOffset"].value("x", 0.f);
        md.moveOffset.y = j["moveOffset"].value("y", 0.f);
    }
    md.animationId = j.value("animationId", "");
    md.animationSpeed = j.value("animationSpeed", 1.f);
    md.startSound = j.value("startSound", "");
    md.hitSound = j.value("hitSound", "");
    md.blockSound = j.value("blockSound", "");
    md.whiffSound = j.value("whiffSound", "");
    md.endSound = j.value("endSound", "");
    md.startEffect = j.value("startEffect", "");
    md.hitEffect = j.value("hitEffect", "");
    md.blockEffect = j.value("blockEffect", "");
    md.endEffect = j.value("endEffect", "");

    if (j.contains("hitboxes")) {
        for (const auto& hb : j["hitboxes"]) md.hitboxes.push_back(FighterCollider::fromJson(hb));
    }
    if (j.contains("hurtboxes")) {
        for (const auto& hb : j["hurtboxes"]) md.hurtboxes.push_back(FighterCollider::fromJson(hb));
    }
    if (j.contains("pushboxes")) {
        for (const auto& hb : j["pushboxes"]) md.pushboxes.push_back(FighterCollider::fromJson(hb));
    }

    if (j.contains("customData")) {
        for (auto& [key, val] : j["customData"].items()) md.customData[key] = val.get<std::string>();
    }
    if (j.contains("customFloats")) {
        for (auto& [key, val] : j["customFloats"].items()) md.customFloats[key] = val.get<float>();
    }
    if (j.contains("customInts")) {
        for (auto& [key, val] : j["customInts"].items()) md.customInts[key] = val.get<int>();
    }
    return md;
}

// =========================================================
// FIGHTER STATS IMPLEMENTATION
// =========================================================

nlohmann::json FighterStats::toJson() const {
    nlohmann::json j;
    j["health"] = health;
    j["maxHealth"] = maxHealth;
    j["meter"] = meter;
    j["maxMeter"] = maxMeter;
    j["secondaryMeter"] = secondaryMeter;
    j["maxSecondaryMeter"] = maxSecondaryMeter;
    j["meterGainRate"] = meterGainRate;
    j["meterLossOnHit"] = meterLossOnHit; j["damageMultiplier"] = damageMultiplier;
    j["defenseMultiplier"] = defenseMultiplier; j["stunResistance"] = stunResistance;
    j["walkSpeed"] = walkSpeed;
    j["backWalkSpeed"] = backWalkSpeed;
    j["dashSpeed"] = dashSpeed;
    j["backDashSpeed"] = backDashSpeed;
    j["jumpSpeed"] = jumpSpeed;
    j["superJumpSpeed"] = superJumpSpeed;
    j["gravity"] = gravity;
    j["pushbackResistance"] = pushbackResistance;
    j["maxAirJumps"] = maxAirJumps;
    j["maxAirDashes"] = maxAirDashes;
    j["canAirBlock"] = canAirBlock;
    j["canTechRoll"] = canTechRoll;
    j["customStats"] = customStats;
    j["customFloats"] = customFloats;
    return j;
}

FighterStats FighterStats::fromJson(const nlohmann::json& j) {
    FighterStats fs;
    fs.health = j.value("health", 1000);
    fs.maxHealth = j.value("maxHealth", 1000);
    fs.meter = j.value("meter", 0);
    fs.maxMeter = j.value("maxMeter", 300);
    fs.secondaryMeter = j.value("secondaryMeter", 0);
    fs.maxSecondaryMeter = j.value("maxSecondaryMeter", 100);
    fs.meterGainRate = j.value("meterGainRate", 10);
    fs.meterLossOnHit = j.value("meterLossOnHit", 0);
    fs.damageMultiplier = j.value("damageMultiplier", 100);
    fs.defenseMultiplier = j.value("defenseMultiplier", 100);
    fs.stunResistance = j.value("stunResistance", 100);
    fs.walkSpeed = j.value("walkSpeed", 3.f);
    fs.backWalkSpeed = j.value("backWalkSpeed", 2.5f);
    fs.dashSpeed = j.value("dashSpeed", 8.f);
    fs.backDashSpeed = j.value("backDashSpeed", 6.f);
    fs.jumpSpeed = j.value("jumpSpeed", 12.f);
    fs.superJumpSpeed = j.value("superJumpSpeed", 18.f);
    fs.gravity = j.value("gravity", 0.8f);
    fs.pushbackResistance = j.value("pushbackResistance", 1.f);
    fs.maxAirJumps = j.value("maxAirJumps", 1);
    fs.maxAirDashes = j.value("maxAirDashes", 1);
    fs.canAirBlock = j.value("canAirBlock", false);
    fs.canTechRoll = j.value("canTechRoll", true);

    if (j.contains("customStats")) {
        for (auto& [key, val] : j["customStats"].items()) fs.customStats[key] = val.get<int>();
    }
    if (j.contains("customFloats")) {
        for (auto& [key, val] : j["customFloats"].items()) fs.customFloats[key] = val.get<float>();
    }
    return fs;
}

// =========================================================
// MOTION INPUT IMPLEMENTATION
// =========================================================

nlohmann::json MotionInput::toJson() const {
    nlohmann::json j;
    j["type"] = static_cast<int>(type);
    j["directions"] = directions;
    j["buttons"] = buttons;
    j["maxTime"] = maxTime;
    j["requiresCharge"] = requiresCharge;
    j["chargeTime"] = chargeTime;
    j["requiresHold"] = requiresHold;
    j["holdTime"] = holdTime;
    j["resultMoveId"] = resultMoveId;
    j["priority"] = priority;
    j["customCondition"] = customCondition;
    return j;
}

MotionInput MotionInput::fromJson(const nlohmann::json& j) {
    MotionInput mi;
    mi.type = static_cast<InputMotionType>(j.value("type", 0));
    if (j.contains("directions")) {
        for (const auto& d : j["directions"]) mi.directions.push_back(d.get<int>());
    }
    if (j.contains("buttons")) {
        for (const auto& b : j["buttons"]) mi.buttons.push_back(b.get<int>());
    }
    mi.maxTime = j.value("maxTime", 0.3f);
    mi.requiresCharge = j.value("requiresCharge", false);
    mi.chargeTime = j.value("chargeTime", 0.5f);
    mi.requiresHold = j.value("requiresHold", false);
    mi.holdTime = j.value("holdTime", 0.5f);
    mi.resultMoveId = j.value("resultMoveId", "");
    mi.priority = j.value("priority", 0);
    mi.customCondition = j.value("customCondition", "");
    return mi;
}

// =========================================================
// CHARACTER DATA IMPLEMENTATION
// =========================================================

nlohmann::json CharacterData::toJson() const {
    nlohmann::json j;
    j["id"] = id;
    j["name"] = name;
    j["displayName"] = displayName;
    j["version"] = version;
    j["author"] = author;
    j["description"] = description;
    j["spriteSheet"] = spriteSheet;
    j["portrait"] = portrait;
    j["icon"] = icon;
    j["palette"] = palette;
    j["spriteSize"] = {{"x", spriteSize.x}, {"y", spriteSize.y}};
    j["scale"] = {{"x", scale.x}, {"y", scale.y}};
    j["origin"] = {{"x", origin.x}, {"y", origin.y}};
    j["stateAnimations"] = stateAnimations;
    j["stats"] = stats.toJson();

    for (const auto& [key, move] : moves) j["moves"][key] = move.toJson();
    for (const auto& motion : motions) j["motions"].push_back(motion.toJson());
    j["sounds"] = sounds;
    j["effects"] = effects;

    j["ai"] = {
        {"enabled", ai.enabled},
        {"difficulty", ai.difficulty},
        {"reactionTime", ai.reactionTime},
        {"preferredMoves", ai.preferredMoves},
        {"moveWeights", ai.moveWeights}
    };
    j["customData"] = customData;
    return j;
}

CharacterData CharacterData::fromJson(const nlohmann::json& j) {
    CharacterData cd;
    cd.id = j.value("id", "");
    cd.name = j.value("name", "");
    cd.displayName = j.value("displayName", "");
    cd.version = j.value("version", "1.0");
    cd.author = j.value("author", "");
    cd.description = j.value("description", "");
    cd.spriteSheet = j.value("spriteSheet", "");
    cd.portrait = j.value("portrait", "");
    cd.icon = j.value("icon", "");
    cd.palette = j.value("palette", "");
    if (j.contains("spriteSize")) {
        cd.spriteSize.x = j["spriteSize"].value("x", 64);
        cd.spriteSize.y = j["spriteSize"].value("y", 64);
    }
    if (j.contains("scale")) {
        cd.scale.x = j["scale"].value("x", 1.f);
        cd.scale.y = j["scale"].value("y", 1.f);
    }
    if (j.contains("origin")) {
        cd.origin.x = j["origin"].value("x", 32.f);
        cd.origin.y = j["origin"].value("y", 64.f);
    }
    if (j.contains("stateAnimations")) {
        for (auto& [key, val] : j["stateAnimations"].items()) cd.stateAnimations[key] = val.get<std::string>();
    }
    if (j.contains("stats")) cd.stats = FighterStats::fromJson(j["stats"]);

    if (j.contains("moves")) {
        for (auto& [key, moveJson] : j["moves"].items()) {
            cd.moves[key] = MoveData::fromJson(moveJson);
        }
    }
    if (j.contains("motions")) {
        for (const auto& m : j["motions"]) cd.motions.push_back(MotionInput::fromJson(m));
    }
    if (j.contains("sounds")) {
        for (auto& [key, val] : j["sounds"].items()) cd.sounds[key] = val.get<std::string>();
    }
    if (j.contains("effects")) {
        for (auto& [key, val] : j["effects"].items()) cd.effects[key] = val.get<std::string>();
    }
    if (j.contains("ai")) {
        cd.ai.enabled = j["ai"].value("enabled", false);
        cd.ai.difficulty = j["ai"].value("difficulty", 5);
        cd.ai.reactionTime = j["ai"].value("reactionTime", 0.1f);
        if (j["ai"].contains("preferredMoves")) {
            for (const auto& move : j["ai"]["preferredMoves"]) cd.ai.preferredMoves.push_back(move.get<std::string>());
        }
        if (j["ai"].contains("moveWeights")) {
            for (auto& [key, val] : j["ai"]["moveWeights"].items()) cd.ai.moveWeights[key] = val.get<int>();
        }
    }
    if (j.contains("customData")) {
        for (auto& [key, val] : j["customData"].items()) cd.customData[key] = val.get<std::string>();
    }
    return cd;
}

bool CharacterData::saveToFile(const std::string& path) const {
    try {
        std::ofstream file(path);
        if (!file.is_open()) return false;
        file << toJson().dump(4);
        WIN_LOG_INFO("Character saved: " + path);
        return true;
    } catch (...) {
        WIN_LOG_ERROR("Failed to save character: " + path);
        return false;
    }
}

bool CharacterData::loadFromFile(const std::string& path) {
    try {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        nlohmann::json j;
        file >> j;
        *this = fromJson(j);
        WIN_LOG_INFO("Character loaded: " + path);
        return true;
    } catch (...) {
        WIN_LOG_ERROR("Failed to load character: " + path);
        return false;
    }
}

// =========================================================
// FIGHTER COMPONENT IMPLEMENTATION
// =========================================================

FighterComponent::FighterComponent() {
    m_stats = FighterStats();
}

bool FighterComponent::loadCharacter(const std::string& filePath) {
    CharacterData data;
    if (!data.loadFromFile(filePath)) return false;
    return loadCharacterFromData(data);
}

bool FighterComponent::loadCharacterFromData(const CharacterData& data) {
    // m_currentMove pointe dans m_moves : il faut l'oublier AVANT de remplacer la map
    m_currentMove = nullptr;
    m_currentAnimationId.clear();
    m_hitboxesConnected.clear();
    m_comboHits.clear();

    m_data = data;
    m_moves = data.moves;
    m_stats = data.stats;
    m_stats.maxHealth = std::max(1, m_stats.maxHealth);
    m_stats.maxMeter = std::max(1, m_stats.maxMeter);
    m_stats.health = std::clamp(m_stats.health, 1, m_stats.maxHealth);
    m_stats.airJumpsLeft = m_stats.maxAirJumps;
    m_stats.airDashesLeft = m_stats.maxAirDashes;
    m_stats.isAirborne = m_stats.isCrouching = m_stats.isBlocking = false;
    m_stats.comboCount = 0;

    m_currentFrame = 0;
    m_hitstunTimer = m_blockstunTimer = m_invincibleTimer = m_armorTimer = m_superFreezeTimer = 0;
    m_comboTimer = 0;
    m_frameAccumulator = 0.f;
    m_isDead = false;
    m_state = FighterState::Idle;
    return true;
}

void FighterComponent::addMove(const MoveData& move) {
    m_moves[move.id] = move;   // map à nœuds : un m_currentMove sur le même id reste valide
}

bool FighterComponent::hasMove(const std::string& id) const {
    return m_moves.find(id) != m_moves.end();
}

MoveData* FighterComponent::getMove(const std::string& id) {
    auto it = m_moves.find(id);
    return it != m_moves.end() ? &it->second : nullptr;
}

void FighterComponent::interruptMove() {
    m_currentMove = nullptr;
    m_currentMoveHit = false;
    m_currentFrame = 0;
    m_hitboxesConnected.clear();
    m_currentAnimationId.clear();
}

void FighterComponent::executeMove(const std::string& moveId) {
    auto it = m_moves.find(moveId);
    if (it == m_moves.end()) return;
    if (m_isDead || isInHitstun() || isInBlockstun() || isInSuperFreeze()) return;
    if (m_state == FighterState::KnockedDown || m_state == FighterState::Grabbed ||
        m_state == FighterState::Victory || m_state == FighterState::Defeat) return;

    MoveData& move = it->second;

    if (move.isAirOnly) {
        if (!m_stats.isAirborne) return;
    } else if (move.isGroundOnly && m_stats.isAirborne) {
        return;
    }
    if (move.meterCost > 0 && m_stats.meter < move.meterCost) return;
    if (move.healthCost > 0 && m_stats.health <= move.healthCost) return;   // un coup ne tue pas son lanceur
    if (m_currentMove && !canCancelTo(moveId)) return;

    if (move.meterCost > 0) spendMeter(move.meterCost);
    if (move.healthCost > 0) m_stats.health -= move.healthCost;

    m_currentMove = &move;
    m_currentMoveHit = false;
    m_currentFrame = 0;
    m_animationTimer = 0.f;
    m_hitboxesConnected.clear();
    setState(FighterState::Attacking);

    if (m_animSystem && !move.animationId.empty()) {
        m_animSystem->play(move.animationId);
        if (move.animationSpeed != 1.f) {
            m_animSystem->setSpeed(move.animationId, move.animationSpeed);
        }
        m_currentAnimationId = move.animationId;
    }

    if (move.onStart && m_entity) {
        auto cb = move.onStart;   // copie : le callback peut lancer un autre coup
        cb(*m_entity);
    }
    playSound(move.startSound);
    spawnEffect(move.startEffect, m_entity ? m_entity->getPosition() : sf::Vector2f{0,0});
}

void FighterComponent::cancelMove(const std::string& moveId) {
    if (m_currentMove && m_currentMove->canCancel && hasMove(moveId)) {
        executeMove(moveId);
    }
}

bool FighterComponent::canCancelTo(const std::string& moveId) const {
    if (!m_currentMove) return true;
    if (!m_currentMove->canCancel) return false;
    return m_currentMove->cancelMoveId == moveId || m_currentMove->superCancelMoveId == moveId;
}

bool FighterComponent::canBlockNow() const {
    if (m_isDead || !m_stats.isBlocking) return false;
    switch (m_state) {
        case FighterState::Idle:
        case FighterState::Moving:
        case FighterState::Crouching:
        case FighterState::Blockstun:
            return !m_stats.isAirborne || m_stats.canAirBlock;
        case FighterState::Jumping:
        case FighterState::Airborne:
            return m_stats.canAirBlock;
        default:
            return false;
    }
}

// Détection pure : trouve la hitbox qui touche et la "consomme" (une hitbox ne touche qu'une fois par coup).
// N'applique rien : utilise attack() ou applyHit().
HitResult FighterComponent::checkHit(FighterComponent& target) {
    HitResult result;
    if (!m_currentMove || m_isDead || &target == this || target.m_isDead || target.isInvincible()) return result;

    auto hitboxes = getActiveHitboxes();
    auto hurtboxes = target.getActiveHurtboxes();

    const FighterCollider* best = nullptr;
    for (const auto& hitbox : hitboxes) {
        if (std::find(m_hitboxesConnected.begin(), m_hitboxesConnected.end(), hitbox.id) != m_hitboxesConnected.end()) continue;
        for (const auto& hurtbox : hurtboxes) {
            if (hitbox.bounds.findIntersection(hurtbox.bounds).has_value()) {
                if (!best || hitbox.priority > best->priority) best = &hitbox;
                break;
            }
        }
    }
    if (!best) return result;

    const float dirSign = (m_facing == "right") ? 1.f : -1.f;

    if (!target.isInHitstun()) resetCombo();   // nouveau combo

    result.hit = true;
    result.moveId = m_currentMove->id;
    result.properties = best->properties | m_currentMove->properties;
    result.hitEffect = best->hitEffect.empty() ? m_currentMove->hitEffect : best->hitEffect;
    result.hitSound = best->hitSound.empty() ? m_currentMove->hitSound : best->hitSound;
    result.hitSpark = best->hitSpark;
    result.pushback = {best->pushback * dirSign, 0.f};
    result.hitVelocity = {best->hitVelocity.x * dirSign, best->hitVelocity.y};
    result.meterGain = m_currentMove->meterGain;

    const int baseDamage = best->damage > 0 ? best->damage : m_currentMove->damage;
    const int chip = best->guardDamage > 0 ? best->guardDamage : m_currentMove->chipDamage;
    result.damage = getScaledDamage(baseDamage);
    result.stun = best->stun;
    result.blockStun = best->blockStun;

    bool blockable = target.canBlockNow();
    if (result.properties & MoveProperty::Low)      blockable = blockable && target.m_stats.isCrouching;
    if (result.properties & MoveProperty::Overhead) blockable = blockable && !target.m_stats.isCrouching;
    if (result.properties & MoveProperty::GuardCrush) {
        if (blockable) result.guardCrush = true;   // parade brisée : le coup passe en entier
        blockable = false;
    }

    if (blockable) {
        result.blocked = true;
        result.damage = chip;
        result.stun = best->blockStun;
        result.meterGain /= 2;
    } else if (target.isAttacking()) {
        result.counter = true;
        result.damage = static_cast<int>(result.damage * 1.2f);
        result.stun = static_cast<int>(result.stun * 1.5f);
    }

    m_hitboxesConnected.push_back(best->id);
    m_currentMoveHit = true;
    return result;
}

void FighterComponent::applyHit(FighterComponent& target, HitResult& r) {
    if (!r.hit) return;
    const MoveData* mv = getMove(r.moveId);   // le coup peut avoir été interrompu depuis la détection
    const sf::Vector2f targetPos = target.m_entity ? target.m_entity->getPosition() : sf::Vector2f{0.f, 0.f};

    if (r.blocked) {
        target.blockDamage(r.damage, r.blockStun);
    } else {
        target.takeDamage(r.damage, r.stun, r.hitVelocity * target.m_unitScale, r.properties);
        if (target.isInHitstun() || target.m_isDead) {   // un coup absorbé par l'armure ne compte pas dans le combo
            ComboHitEntry e{r.damage, r.moveId, m_currentFrame, r.counter};
            addComboHit(e);
        }
    }
    target.applyPushback(r.pushback * target.m_stats.pushbackResistance);

    addMeter(r.meterGain);
    r.kill = target.m_isDead;

    playSound(r.blocked ? (mv ? mv->blockSound : std::string()) : r.hitSound);
    spawnEffect(r.hitSpark.empty() ? (r.blocked && mv ? mv->blockEffect : r.hitEffect) : r.hitSpark, targetPos);

    if (mv && m_entity && target.m_entity) {
        if (r.blocked) { auto cb = mv->onBlock; if (cb) cb(*m_entity, *target.m_entity); }
        else           { auto cb = mv->onHit;   if (cb) cb(*m_entity, *target.m_entity, r); }
    }
    if (m_onHitDealt) { auto cb = m_onHitDealt; cb(*this, r); }
    if (target.m_onHitReceived) { auto cb = target.m_onHitReceived; cb(target, r); }
}

HitResult FighterComponent::attack(FighterComponent& target) {
    HitResult r = checkHit(target);
    if (r.hit) applyHit(target, r);
    return r;
}

void FighterComponent::die() {
    if (m_isDead) return;
    m_isDead = true;
    m_stats.health = 0;
    m_hitstunTimer = m_blockstunTimer = 0;
    interruptMove();
    setState(FighterState::KnockedDown);
    if (m_onDeath) { auto cb = m_onDeath; cb(*this); }   // une seule fois
}

void FighterComponent::takeDamage(int damage, int stun, const sf::Vector2f& hitVelocity, MoveProperty properties) {
    if (m_isDead || isInvincible()) return;

    int finalDamage = std::max(0, damage * std::max(0, m_stats.defenseMultiplier) / 100);

    if (hasArmor() && !(properties & MoveProperty::Armor)) {
        // l'armure encaisse : demi-dégâts, pas de stun, pas d'interruption
        m_stats.health = std::max(0, m_stats.health - finalDamage / 2);
        addMeter(m_stats.meterGainRate);
        if (m_stats.health <= 0) die();
        return;
    }

    m_stats.health = std::max(0, m_stats.health - finalDamage);
    addMeter(m_stats.meterGainRate);
    if (m_stats.health <= 0) { die(); return; }

    if (stun > 0) {
        interruptMove();
        m_stats.currentStun += stun;
        m_hitstunTimer = stun;
        setState(FighterState::Hitstun);
    }

    if (m_entity && (hitVelocity.x != 0.f || hitVelocity.y != 0.f)) {
        if (hitVelocity.y < 0.f && !m_stats.isAirborne) {     // lancer : le fighter quitte le sol
            if (!m_groundYInitialized) { m_groundY = m_entity->getPosition().y; m_groundYInitialized = true; }
            m_stats.isAirborne = true;
        }
        m_entity->setVelocity(hitVelocity);
    }
}

void FighterComponent::blockDamage(int damage, int blockStun) {
    if (m_isDead) return;
    int finalDamage = std::max(0, damage * std::max(0, m_stats.defenseMultiplier) / 100);
    m_stats.health = std::max(0, m_stats.health - finalDamage);
    addMeter(5);
    if (m_stats.health <= 0) { die(); return; }

    interruptMove();
    m_blockstunTimer = std::max(1, blockStun);
    setState(FighterState::Blockstun);
}

void FighterComponent::addMeter(int amount) {
    if (amount == 0) return;
    m_stats.meter = std::clamp(m_stats.meter + amount, 0, m_stats.maxMeter);
    if (m_onMeterChanged) m_onMeterChanged(*this, m_stats.meter);
}

void FighterComponent::spendMeter(int amount) {
    m_stats.meter = std::clamp(m_stats.meter - amount, 0, m_stats.maxMeter);
    if (m_onMeterChanged) m_onMeterChanged(*this, m_stats.meter);
}

void FighterComponent::addSecondaryMeter(int amount) {
    m_stats.secondaryMeter = std::clamp(m_stats.secondaryMeter + amount, 0, m_stats.maxSecondaryMeter);
}

void FighterComponent::spendSecondaryMeter(int amount) {
    m_stats.secondaryMeter = std::clamp(m_stats.secondaryMeter - amount, 0, m_stats.maxSecondaryMeter);
}

void FighterComponent::resetCombo() {
    m_comboHits.clear();
    m_stats.comboCount = 0;
    m_comboTimer = 0;
}

void FighterComponent::addComboHit(const ComboHitEntry& hit) {
    m_comboHits.push_back(hit);
    m_stats.comboCount++;
    m_comboTimer = m_comboResetFrames;
}

int FighterComponent::getScaledDamage(int baseDamage) const {
    float scale = std::max(0, m_stats.damageMultiplier) / 100.f;
    for (int i = 0; i < m_stats.comboCount && i < 10; i++) scale *= 0.85f;
    int scaled = static_cast<int>(baseDamage * scale);
    return (baseDamage > 0 && scaled < 1) ? 1 : scaled;
}

void FighterComponent::setState(FighterState state) {
    if (state == m_state) return;
    FighterState oldState = m_state;
    m_state = state;
    if (m_onStateChanged) m_onStateChanged(*this, oldState, state);
}

void FighterComponent::setFacing(const std::string& facing) {
    m_facing = facing;
    if (m_entity) {
        m_entity->setFlipX(facing == "left");
    }
}

void FighterComponent::setInvincible(int frames) { m_invincibleTimer = frames; }
void FighterComponent::setArmor(int frames) { m_armorTimer = frames; }
void FighterComponent::setSuperFreeze(int frames) {
    m_superFreezeTimer = frames;
    if (frames > 0) setState(FighterState::SuperFreeze);
}

void FighterComponent::walk(int dir) {
    if (m_state != FighterState::Idle && m_state != FighterState::Moving) return;
    const bool facingRight = (m_facing == "right");
    const bool backward = (dir < 0) == facingRight;
    const float speed = backward ? m_stats.backWalkSpeed : m_stats.walkSpeed;
    if (m_entity) {
        m_entity->setVelocity({dir * speed * m_unitScale, m_entity->getVelocity().y});
    }
    if (!m_facingLocked) setFacing(dir < 0 ? "left" : "right");
    setState(FighterState::Moving);
}

void FighterComponent::moveLeft()  { walk(-1); }
void FighterComponent::moveRight() { walk(1); }

void FighterComponent::stopMoving() {
    if (m_entity && !m_stats.isAirborne) {
        m_entity->setVelocity({0.f, m_entity->getVelocity().y});
    }
    if (m_state == FighterState::Moving) setState(FighterState::Idle);
}

void FighterComponent::dash(bool forward) {
    const bool air = m_stats.isAirborne;
    if (air) {
        if (m_state != FighterState::Jumping || m_stats.airDashesLeft <= 0) return;
        m_stats.airDashesLeft--;
    } else if (m_state != FighterState::Idle && m_state != FighterState::Moving) {
        return;
    }
    const bool right = (m_facing == "right") == forward;
    const float speed = (forward ? m_stats.dashSpeed : m_stats.backDashSpeed) * m_unitScale;
    if (m_entity) m_entity->setVelocity({right ? speed : -speed, air ? 0.f : m_entity->getVelocity().y});
    setInvincible(forward ? 10 : 8);
    if (!air) setState(FighterState::Moving);
}

void FighterComponent::dashForward()  { dash(true); }
void FighterComponent::dashBackward() { dash(false); }

void FighterComponent::jump() {
    const bool canStart = m_state == FighterState::Idle || m_state == FighterState::Moving ||
                          m_state == FighterState::Crouching || m_state == FighterState::Jumping;
    if (m_isDead || !canStart) return;
    if (!m_groundYInitialized && m_entity) {
        m_groundY = m_entity->getPosition().y;
        m_groundYInitialized = true;
    }
    if (m_stats.isAirborne) {
        if (m_stats.airJumpsLeft > 0) {
            if (m_entity) m_entity->setVelocity({m_entity->getVelocity().x, -m_stats.jumpSpeed * m_unitScale});
            m_stats.airJumpsLeft--;
        }
    } else {
        if (m_entity) m_entity->setVelocity({m_entity->getVelocity().x, -m_stats.jumpSpeed * m_unitScale});
        m_stats.isAirborne = true;
        m_stats.isCrouching = false;
        m_stats.airJumpsLeft = m_stats.maxAirJumps;
        m_stats.airDashesLeft = m_stats.maxAirDashes;
        setState(FighterState::Jumping);
    }
}

void FighterComponent::superJump() {
    const bool canStart = m_state == FighterState::Idle || m_state == FighterState::Moving ||
                          m_state == FighterState::Crouching;
    if (m_isDead || !canStart || m_stats.isAirborne) return;
    if (!m_groundYInitialized && m_entity) {
        m_groundY = m_entity->getPosition().y;
        m_groundYInitialized = true;
    }
    if (m_entity) m_entity->setVelocity({m_entity->getVelocity().x, -m_stats.superJumpSpeed * m_unitScale});
    m_stats.isAirborne = true;
    m_stats.isCrouching = false;
    m_stats.airJumpsLeft = m_stats.maxAirJumps;
    m_stats.airDashesLeft = m_stats.maxAirDashes;
    setState(FighterState::Jumping);
}

void FighterComponent::crouch() {
    if (m_isDead || m_stats.isAirborne) return;
    if (m_state != FighterState::Idle && m_state != FighterState::Moving && m_state != FighterState::Crouching) return;
    m_stats.isCrouching = true;
    if (m_entity) m_entity->setVelocity({0.f, m_entity->getVelocity().y});
    setState(FighterState::Crouching);
}

void FighterComponent::stand() {
    m_stats.isCrouching = false;
    if (m_state == FighterState::Crouching) {
        setState(FighterState::Idle);
    }
}

void FighterComponent::block(bool enable) {
    m_stats.isBlocking = enable;
}

std::vector<FighterCollider> FighterComponent::getActiveHitboxes() {
    std::vector<FighterCollider> active;
    if (!m_currentMove) return active;

    int index = 0;
    for (auto& hitbox : m_currentMove->hitboxes) {
        const int idx = index++;
        if (m_currentFrame >= hitbox.startFrame && m_currentFrame <= hitbox.endFrame) {
            FighterCollider h = hitbox;
            if (h.id.empty()) h.id = "#" + std::to_string(idx);   // identifiant stable : une hitbox = un contact
            if (m_entity) {
                float ox = (m_facing == "left")
                    ? (-hitbox.offset.x - hitbox.bounds.size.x)
                    : hitbox.offset.x;
                h.bounds.position = {
                    m_entity->getPosition().x + ox,
                    m_entity->getPosition().y + hitbox.offset.y
                };
            }
            active.push_back(h);
        }
    }
    return active;
}

std::vector<FighterCollider> FighterComponent::getActiveHurtboxes() {
    std::vector<FighterCollider> active;

    if (m_currentMove && !m_currentMove->hurtboxes.empty()) {
        for (auto& hurtbox : m_currentMove->hurtboxes) {
            if (m_currentFrame >= hurtbox.startFrame && m_currentFrame <= hurtbox.endFrame) {
                FighterCollider h = hurtbox;
                if (m_entity) {
                    float ox = (m_facing == "left")
                        ? (-hurtbox.offset.x - hurtbox.bounds.size.x)
                        : hurtbox.offset.x;
                    h.bounds.position = {
                        m_entity->getPosition().x + ox,
                        m_entity->getPosition().y + hurtbox.offset.y
                    };
                }
                active.push_back(h);
            }
        }
    }

    if (active.empty() && m_entity) {
        FighterCollider defaultHurtbox;
        defaultHurtbox.type = HitboxType::Hurtbox;
        const float h = m_stats.isCrouching ? 50.f : 80.f;   // accroupi : hurtbox plus basse
        defaultHurtbox.bounds = sf::FloatRect(
            {m_entity->getPosition().x - 20, m_entity->getPosition().y + 20 - h},
            {40.f, h}
        );
        active.push_back(defaultHurtbox);
    }

    return active;
}

sf::FloatRect FighterComponent::getPushbox() const {
    if (m_entity) {
        return sf::FloatRect(
            {m_entity->getPosition().x - 25, m_entity->getPosition().y - 70},
            {50.f, 90.f}
        );
    }
    return sf::FloatRect({0.f, 0.f}, {0.f, 0.f});
}

int FighterComponent::getCustomStat(const std::string& key) const {
    auto it = m_stats.customStats.find(key);
    return it != m_stats.customStats.end() ? it->second : 0;
}

void FighterComponent::setCustomStat(const std::string& key, int value) {
    m_stats.customStats[key] = value;
}

float FighterComponent::getCustomFloat(const std::string& key) const {
    auto it = m_stats.customFloats.find(key);
    return it != m_stats.customFloats.end() ? it->second : 0.f;
}

void FighterComponent::setCustomFloat(const std::string& key, float value) {
    m_stats.customFloats[key] = value;
}

void FighterComponent::playSound(const std::string& soundId) {
    if (m_audio && !soundId.empty() && m_audio->isLoaded(soundId)) {
        m_audio->playSFX(soundId, 0.6f);
    }
}

void FighterComponent::spawnEffect(const std::string& effectId, const sf::Vector2f& position) {
    if (m_particles && !effectId.empty() && m_particles->hasEmitter(effectId)) {
        m_particles->setPosition(effectId, position);
        m_particles->burst(effectId, 1);
    }
}

void FighterComponent::updateAnimation() {
    if (!m_animSystem || m_currentAnimationId.empty()) return;

    if (m_animSystem->isFinished()) {
        m_currentAnimationId.clear();
    }
}

void FighterComponent::updateMove() {
    if (!m_currentMove) return;

    m_currentFrame++;

    updateAnimation();

    // petit élan du coup (moveSpeed en px/frame, dans le sens du regard)
    if (m_currentMove->moveSpeed != 0.f && m_entity && !m_stats.isAirborne) {
        const float dir = (m_facing == "right") ? 1.f : -1.f;
        m_entity->setVelocity({dir * m_currentMove->moveSpeed * m_unitScale, m_entity->getVelocity().y});
    }

    if (m_currentFrame >= m_currentMove->totalFrames) {
        MoveData* finished = m_currentMove;
        m_currentMove = nullptr;                 // d'abord : les callbacks peuvent lancer un autre coup
        m_hitboxesConnected.clear();
        m_currentAnimationId.clear();
        if (!m_currentMoveHit && finished->onWhiff && m_entity) {
            auto cb = finished->onWhiff; cb(*m_entity);
        }
        if (finished->onEnd && m_entity) {
            auto cb = finished->onEnd; cb(*m_entity);
        }
        playSound(finished->endSound);
        spawnEffect(finished->endEffect, m_entity ? m_entity->getPosition() : sf::Vector2f{0,0});
        if (!m_currentMove && m_state == FighterState::Attacking) {
            setState(m_stats.isAirborne ? FighterState::Jumping
                                        : (m_stats.isCrouching ? FighterState::Crouching : FighterState::Idle));
        }
        return;
    }

    if (m_currentMove->onUpdate && m_entity) {
        float progress = (m_currentMove->totalFrames > 0) ? (m_currentFrame / (float)m_currentMove->totalFrames) : 0.f;
        auto cb = m_currentMove->onUpdate;
        cb(*m_entity, progress);
    }
}

void FighterComponent::updateTimers() {
    if (m_hitstunTimer > 0) {
        m_hitstunTimer--;
        if (m_hitstunTimer == 0) {
            m_stats.currentStun = 0;
            if (m_state == FighterState::Hitstun) {
                setState(m_stats.isAirborne ? FighterState::Jumping : FighterState::Idle);
            }
        }
    }

    if (m_blockstunTimer > 0) {
        m_blockstunTimer--;
        if (m_blockstunTimer == 0 && m_state == FighterState::Blockstun) {
            setState(m_stats.isAirborne ? FighterState::Jumping : FighterState::Idle);
        }
    }

    if (m_invincibleTimer > 0) m_invincibleTimer--;
    if (m_armorTimer > 0) m_armorTimer--;
}

void FighterComponent::updateMovement(float dt) {
    if (!m_entity) return;

    sf::Vector2f vel = m_entity->getVelocity();

    if (!m_stats.isAirborne) {
        if (m_state == FighterState::Hitstun || m_state == FighterState::Blockstun) {
            vel.x *= std::pow(0.95f, dt * 60.f);
            m_entity->setVelocity(vel);
        } else if (m_state == FighterState::Moving && std::abs(vel.x) < 0.5f) {
            setState(FighterState::Idle);   // plus de vitesse : fin de la marche / du dash
        }
        return;
    }

    if (!m_groundYInitialized) {
        m_groundY = m_entity->getPosition().y;
        m_groundYInitialized = true;
    }
    // gravité px/frame² -> px/s² (Entity intègre lui-même la vitesse ; voir setIntegratePosition)
    vel.y += m_stats.gravity * m_unitScale * m_unitScale * dt;
    m_entity->setVelocity(vel);
    if (m_integratePosition) m_entity->setPosition(m_entity->getPosition() + vel * dt);

    if (m_entity->getPosition().y >= m_groundY && vel.y >= 0.f) {
        m_entity->setPosition({m_entity->getPosition().x, m_groundY});
        m_entity->setVelocity({m_hitstunTimer > 0 ? vel.x : 0.f, 0.f});
        m_stats.isAirborne = false;
        m_stats.airJumpsLeft = m_stats.maxAirJumps;
        m_stats.airDashesLeft = m_stats.maxAirDashes;
        // on ne casse ni un coup en cours ni un hitstun
        if (m_state == FighterState::Jumping || m_state == FighterState::Airborne) setState(FighterState::Idle);
    }
}

void FighterComponent::updateComboTimer() {
    if (m_comboTimer > 0) {
        m_comboTimer--;
        if (m_comboTimer == 0) {
            resetCombo();
        }
    }
}

void FighterComponent::applyPushback(const sf::Vector2f& pushback) {
    if (m_entity) {
        m_entity->setPosition(m_entity->getPosition() + pushback);
    }
}

void FighterComponent::stepFrame() {
    updateMove();
    updateTimers();
    updateComboTimer();
}

void FighterComponent::resetForRound(const sf::Vector2f* spawn) {
    m_currentMove = nullptr;
    m_currentAnimationId.clear();
    m_hitboxesConnected.clear();
    m_comboHits.clear();
    m_currentMoveHit = false;
    m_currentFrame = 0;
    m_hitstunTimer = m_blockstunTimer = m_invincibleTimer = m_armorTimer = m_superFreezeTimer = 0;
    m_comboTimer = 0;
    m_frameAccumulator = 0.f;
    m_isDead = false;
    m_stats.health = m_stats.maxHealth;
    m_stats.currentStun = 0;
    m_stats.comboCount = 0;
    m_stats.isAirborne = m_stats.isCrouching = m_stats.isBlocking = false;
    m_stats.airJumpsLeft = m_stats.maxAirJumps;
    m_stats.airDashesLeft = m_stats.maxAirDashes;
    m_state = FighterState::Idle;
    if (m_entity) {
        m_entity->setVelocity({0.f, 0.f});
        if (spawn) {
            m_entity->setPosition(*spawn);
            m_groundY = spawn->y;
            m_groundYInitialized = true;
        }
    }
}

void FighterComponent::update(float dt, bool paused) {
    if (paused) return;
    dt = std::clamp(dt, 0.f, 0.25f);

    if (m_superFreezeTimer > 0) {
        // gel du super : seul ce fighter avance (l'adversaire est mis en pause par le manager)
        m_frameAccumulator += dt;
        while (m_frameAccumulator >= kFrameTime && m_superFreezeTimer > 0) {
            m_frameAccumulator -= kFrameTime;
            if (--m_superFreezeTimer == 0 && m_state == FighterState::SuperFreeze) setState(FighterState::Idle);
        }
        return;
    }

    // Coups, stuns et timers sont en FRAMES : ils avancent à 60 Hz quel que soit le framerate
    m_frameAccumulator += dt;
    while (m_frameAccumulator >= kFrameTime) {
        m_frameAccumulator -= kFrameTime;
        stepFrame();
    }
    updateMovement(dt);
}

// =========================================================
// FIGHTING GAME MANAGER IMPLEMENTATION
// =========================================================

FightingGameManager::FightingGameManager() {
    WIN_LOG_INFO("FightingGameManager initialized");
}

bool FightingGameManager::registerCharacter(const std::string& id, const std::string& filePath) {
    CharacterData data;
    if (data.loadFromFile(filePath)) {
        if (data.id.empty()) data.id = id;
        m_characters[id] = data;
        WIN_LOG_INFO("Character registered: " + id);
        return true;
    }
    return false;
}

bool FightingGameManager::registerCharacter(const CharacterData& data) {
    m_characters[data.id] = data;
    WIN_LOG_INFO("Character registered: " + data.id);
    return true;
}

CharacterData* FightingGameManager::getCharacter(const std::string& id) {
    auto it = m_characters.find(id);
    return it != m_characters.end() ? &it->second : nullptr;
}

// Le manager possède maintenant les fighters qu'il crée (avant : détruits tout de suite, pointeur invalide)
FighterComponent* FightingGameManager::createFighter(const std::string& characterId, Entity& entity) {
    auto it = m_characters.find(characterId);
    if (it == m_characters.end()) {
        WIN_LOG_ERROR("Character not found: " + characterId);
        return nullptr;
    }

    auto fighter = std::make_unique<FighterComponent>();
    fighter->loadCharacterFromData(it->second);
    fighter->setEntity(entity);
    fighter->setFacingLocked(true);
    if (m_eventBus) fighter->setEventBus(*m_eventBus);
    if (m_audio) fighter->setAudioManager(*m_audio);

    FighterComponent* ptr = fighter.get();
    m_owned.push_back(std::move(fighter));
    m_fighters.push_back(ptr);
    return ptr;
}

void FightingGameManager::addFighter(FighterComponent* fighter) {
    if (fighter && std::find(m_fighters.begin(), m_fighters.end(), fighter) == m_fighters.end()) {
        fighter->setFacingLocked(true);   // le manager gère l'orientation (face à l'adversaire)
        m_fighters.push_back(fighter);
    }
}

void FightingGameManager::removeFighter(FighterComponent* fighter) {
    auto it = std::find(m_fighters.begin(), m_fighters.end(), fighter);
    if (it != m_fighters.end()) m_fighters.erase(it);
    m_owned.erase(std::remove_if(m_owned.begin(), m_owned.end(),
        [fighter](const std::unique_ptr<FighterComponent>& p) { return p.get() == fighter; }), m_owned.end());
    if (m_gameWinner == fighter) m_gameWinner = nullptr;
}

void FightingGameManager::startGame(int maxRounds, float roundTime) {
    m_maxRounds = std::max(1, maxRounds);
    m_roundTime = roundTime;
    m_currentRound = 1;
    m_gameActive = true;
    m_pendingGameEnd = false;
    m_gameWinner = nullptr;
    for (auto* f : m_fighters) if (f) f->resetWins();
    startRound();
}

void FightingGameManager::endGame() {
    m_gameActive = false;
    m_roundActive = false;
    m_pendingGameEnd = false;
    m_intermission = 0.f;
}

void FightingGameManager::startRound() {
    m_currentRoundTime = m_roundTime;
    m_roundActive = true;
    m_intermission = 0.f;

    for (size_t i = 0; i < m_fighters.size(); i++) {
        if (!m_fighters[i]) continue;
        const bool useSpawn = m_hasSpawns && i < 2;
        m_fighters[i]->resetForRound(useSpawn ? &m_spawn[i] : nullptr);
    }
    updateFacing();

    if (m_onRoundStart) m_onRoundStart(m_currentRound, m_maxRounds);
}

void FightingGameManager::endRound(FighterComponent& winner) {
    finishRound(&winner);
}

void FightingGameManager::endRoundDraw() {
    finishRound(nullptr);
}

// Fin de round : victoire/défaite, manche gagnée, fin de partie. La suite (round suivant ou fin de partie)
// part après m_roundEndDelay pour laisser jouer les poses de victoire / K.O.
void FightingGameManager::finishRound(FighterComponent* winner) {
    if (!m_roundActive) return;   // déjà terminé (évite le double comptage)
    m_roundActive = false;

    FighterComponent* loser = nullptr;
    for (auto* f : m_fighters) {
        if (!f) continue;
        if (winner) {
            if (f == winner) { f->addWin(); f->setState(FighterState::Victory); }
            else {
                if (!loser) loser = f;
                f->setState(FighterState::Defeat);
            }
        } else {
            f->addWin();   // égalité : chacun marque la manche
        }
    }

    if (m_onRoundEnd && m_fighters.size() >= 2) {
        FighterComponent* a = winner ? winner : m_fighters[0];
        FighterComponent* b = winner ? loser : m_fighters[1];
        if (a && b) m_onRoundEnd(*a, *b);
    }

    const int needed = m_maxRounds / 2 + 1;
    FighterComponent* leader = nullptr;
    int best = -1;
    bool tie = false;
    for (auto* f : m_fighters) {
        if (!f) continue;
        if (f->getWins() > best) { best = f->getWins(); leader = f; tie = false; }
        else if (f->getWins() == best) tie = true;
    }

    // Fin de partie : majorité atteinte, ou tous les rounds joués avec un leader ; plafond anti-boucle infinie
    const bool over = leader && ((best >= needed && !tie) ||
                                 (m_currentRound >= m_maxRounds && !tie) ||
                                 (m_currentRound >= m_maxRounds + 3));
    if (over) {
        m_gameWinner = leader;
        m_pendingGameEnd = true;
    }
    m_intermission = std::max(0.f, m_roundEndDelay);
    if (m_intermission <= 0.f) advanceAfterRound();
}

void FightingGameManager::advanceAfterRound() {
    m_intermission = 0.f;
    if (m_pendingGameEnd) {
        FighterComponent* w = m_gameWinner;
        endGame();
        if (m_onGameEnd && w) m_onGameEnd(*w);
    } else {
        m_currentRound++;
        startRound();
    }
}

void FightingGameManager::resetRound() {
    for (size_t i = 0; i < m_fighters.size(); i++) {
        if (m_fighters[i]) m_fighters[i]->resetForRound(m_hasSpawns && i < 2 ? &m_spawn[i] : nullptr);
    }
    m_currentRoundTime = m_roundTime;
    updateFacing();
}

// Chaque fighter regarde l'adversaire le plus proche (seulement quand il peut se retourner)
void FightingGameManager::updateFacing() {
    for (auto* f : m_fighters) {
        if (!f || !f->getEntity() || f->isDead()) continue;
        const FighterState s = f->getState();
        const bool canTurn = s == FighterState::Idle || s == FighterState::Moving ||
                             s == FighterState::Crouching || s == FighterState::Blockstun;
        if (!canTurn || f->isAirborne()) continue;

        FighterComponent* nearest = nullptr;
        float bestDist = 0.f;
        for (auto* o : m_fighters) {
            if (!o || o == f || !o->getEntity()) continue;
            float d = std::abs(o->getEntity()->getPosition().x - f->getEntity()->getPosition().x);
            if (!nearest || d < bestDist) { nearest = o; bestDist = d; }
        }
        if (!nearest) continue;
        const bool right = nearest->getEntity()->getPosition().x >= f->getEntity()->getPosition().x;
        const std::string want = right ? "right" : "left";
        if (f->getFacing() != want) f->setFacing(want);
    }
}

void FightingGameManager::separateFighters() {
    for (size_t i = 0; i < m_fighters.size(); i++) {
        for (size_t j = i + 1; j < m_fighters.size(); j++) {
            auto *a = m_fighters[i], *b = m_fighters[j];
            if (!a || !b || !a->getEntity() || !b->getEntity() || a->isDead() || b->isDead()) continue;
            auto inter = a->getPushbox().findIntersection(b->getPushbox());
            if (!inter.has_value()) continue;
            const float push = inter->size.x * 0.5f;
            const float dir = (a->getEntity()->getPosition().x <= b->getEntity()->getPosition().x) ? -1.f : 1.f;
            a->applyPushback({dir * push, 0.f});
            b->applyPushback({-dir * push, 0.f});
        }
    }
    if (m_stageBounded) {
        for (auto* f : m_fighters) {
            if (!f || !f->getEntity()) continue;
            sf::Vector2f p = f->getEntity()->getPosition();
            const float x = std::clamp(p.x, m_stageLeft, m_stageRight);
            if (x != p.x) f->getEntity()->setPosition({x, p.y});
        }
    }
}

void FightingGameManager::resolveHits() {
    struct Pending { FighterComponent* attacker; FighterComponent* target; HitResult result; };
    std::vector<Pending> pending;

    // 1) détection de TOUS les coups avant d'en appliquer un : sinon le premier touché interrompt le coup
    //    de l'autre et les échanges (trades) sont impossibles.
    for (auto* a : m_fighters) {
        if (!a || a->isDead()) continue;
        for (auto* t : m_fighters) {
            if (!t || t == a) continue;
            HitResult r = a->checkHit(*t);
            if (r.hit) pending.push_back({a, t, r});
        }
    }
    // 2) application
    for (auto& p : pending) {
        p.attacker->applyHit(*p.target, p.result);
        // cible acculée au mur : le recul est renvoyé à l'attaquant
        if (m_stageBounded && p.target->getEntity() && p.attacker->getEntity()) {
            const float tx = p.target->getEntity()->getPosition().x;
            if (tx <= m_stageLeft + 1.f || tx >= m_stageRight - 1.f) {
                p.attacker->applyPushback({-p.result.pushback.x * 0.5f, 0.f});
            }
        }
    }
}

void FightingGameManager::checkRoundEnd() {
    if (m_fighters.size() < 2) return;
    int alive = 0;
    FighterComponent* last = nullptr;
    for (auto* f : m_fighters) if (f && !f->isDead()) { alive++; last = f; }
    if (alive == 0) finishRound(nullptr);
    else if (alive == 1) finishRound(last);
}

void FightingGameManager::update(float dt) {
    if (!m_gameActive) return;

    bool anyFreeze = false;
    for (auto* f : m_fighters) if (f && f->isInSuperFreeze()) anyFreeze = true;
    for (auto* f : m_fighters) if (f) f->update(dt, anyFreeze && !f->isInSuperFreeze());

    if (!m_roundActive) {
        if (m_intermission > 0.f) {
            m_intermission -= dt;
            if (m_intermission <= 0.f) advanceAfterRound();
        }
        return;
    }
    if (anyFreeze) return;   // temps et coups gelés pendant un super

    updateFacing();
    resolveHits();
    separateFighters();

    if (m_roundTime > 0.f) {   // roundTime <= 0 : temps infini (entraînement)
        m_currentRoundTime = std::max(0.f, m_currentRoundTime - dt);
        if (m_onTimerUpdate) m_onTimerUpdate(m_currentRoundTime);
    }

    checkRoundEnd();
    if (!m_roundActive) return;

    if (m_roundTime > 0.f && m_currentRoundTime <= 0.f && m_fighters.size() >= 2) {
        // temps écoulé : le plus de vie (en %) gagne, égalité = manche nulle
        FighterComponent* winner = nullptr;
        float best = -1.f;
        bool tie = false;
        for (auto* f : m_fighters) {
            if (!f) continue;
            float hp = f->getHealthPercent();
            if (hp > best + 1e-6f) { best = hp; winner = f; tie = false; }
            else if (std::abs(hp - best) <= 1e-6f) tie = true;
        }
        finishRound(tie ? nullptr : winner);
    }
}

// =========================================================
// INPUT MOTION DETECTOR IMPLEMENTATION
// =========================================================

namespace {
// "6" accepte aussi 3 et 9 ; "4" accepte 1 et 7 ; "2" accepte 1 et 3 ; "8" accepte 7 et 9
bool dirMatches(int entry, int want) {
    if (entry == want) return true;
    switch (want) {
        case 4: return entry == 1 || entry == 7;
        case 6: return entry == 3 || entry == 9;
        case 2: return entry == 1 || entry == 3;
        case 8: return entry == 7 || entry == 9;
        default: return false;
    }
}
// composantes : 0 = arrière, 1 = avant, 2 = bas, 3 = haut
bool dirHasComp(int dir, int comp) {
    switch (comp) {
        case 0: return dir == 1 || dir == 4 || dir == 7;
        case 1: return dir == 3 || dir == 6 || dir == 9;
        case 2: return dir == 1 || dir == 2 || dir == 3;
        case 3: return dir == 7 || dir == 8 || dir == 9;
    }
    return false;
}
int compOf(int cardinal) {
    switch (cardinal) { case 4: return 0; case 6: return 1; case 2: return 2; case 8: return 3; }
    return 0;
}
}

InputMotionDetector::InputMotionDetector() {
    m_directionBuffer.reserve(32);
    m_buttonBuffer.reserve(32);
}

// Direction logique (pavé numérique) : 6 = vers l'adversaire, 4 = en arrière (selon setFacingRight)
int InputMotionDetector::getCurrentDirection8Way() const {
    if (!m_input) return 5;

    int x = 0, y = 0;   // x : -1 gauche / +1 droite ; y : -1 haut / +1 bas
    if (!m_dirActions[0].empty() || !m_dirActions[1].empty()) {
        if (!m_dirActions[0].empty() && m_input->isActionHeld(m_dirActions[0])) x -= 1;
        if (!m_dirActions[1].empty() && m_input->isActionHeld(m_dirActions[1])) x += 1;
        if (!m_dirActions[2].empty() && m_input->isActionHeld(m_dirActions[2])) y -= 1;
        if (!m_dirActions[3].empty() && m_input->isActionHeld(m_dirActions[3])) y += 1;
    } else {
        float lx = m_input->getLeftX(), ly = m_input->getLeftY();
        x = lx < -50.f ? -1 : (lx > 50.f ? 1 : 0);
        y = ly < -50.f ? -1 : (ly > 50.f ? 1 : 0);
    }
    if (!m_facingRight) x = -x;   // les motions sont écrites "face à droite"

    static const int table[3][3] = {{7, 8, 9}, {4, 5, 6}, {1, 2, 3}};
    return table[y + 1][x + 1];
}

void InputMotionDetector::updateBuffers(float dt) {
    m_currentTime += dt;

    // directions (le neutre 5 est enregistré : sinon "6 5 6" (dash) et les relâchements sont invisibles)
    const int currentDir = getCurrentDirection8Way();
    m_currentDir = currentDir;
    if (m_directionBuffer.empty() ? currentDir != 5 : m_directionBuffer.back().second != currentDir) {
        m_directionBuffer.push_back({m_currentTime, currentDir});
    }

    // boutons
    for (size_t i = 0; i < m_buttonActions.size(); i++) {
        const int id = static_cast<int>(i) + 1;
        if (m_buttonActions[i].empty()) continue;
        if (m_input->isActionPressed(m_buttonActions[i])) m_buttonBuffer.push_back({m_currentTime, id});
        if (m_input->isActionHeld(m_buttonActions[i])) {
            if (!m_buttonHeldSince.count(id)) m_buttonHeldSince[id] = m_currentTime;
        } else {
            m_buttonHeldSince.erase(id);
            m_holdFired.erase(id);
        }
    }

    // charge : temps continu passé dans chaque composante, mémorisé au relâchement
    for (int c = 0; c < 4; c++) {
        if (dirHasComp(currentDir, c)) {
            m_chargeTime[c] += dt;
        } else if (m_chargeTime[c] > 0.f) {
            m_chargeSaved[c] = m_chargeTime[c];
            m_chargeSavedAt[c] = m_currentTime;
            m_chargeTime[c] = 0.f;
        }
    }

    // la fenêtre de purge couvre la plus longue motion (avant : 0.3 s fixes, donc une charge de 0.5 s était impossible)
    while (!m_directionBuffer.empty() && m_currentTime - m_directionBuffer.front().first > m_window) {
        m_directionBuffer.erase(m_directionBuffer.begin());
    }
    while (!m_buttonBuffer.empty() && m_currentTime - m_buttonBuffer.front().first > m_window) {
        m_buttonBuffer.erase(m_buttonBuffer.begin());
    }
}

// Suite de directions dans l'ordre (entrées intermédiaires tolérées), dans la fenêtre maxTime
bool InputMotionDetector::checkDirectionSequence(const std::vector<int>& sequence, float maxTime, bool requireLast) {
    if (sequence.empty() || m_directionBuffer.empty()) return false;
    size_t si = 0;
    for (size_t k = 0; k < m_directionBuffer.size(); k++) {
        const auto& e = m_directionBuffer[k];
        if (m_currentTime - e.first > maxTime) continue;
        if (dirMatches(e.second, sequence[si])) {
            if (++si == sequence.size()) return !requireLast || k == m_directionBuffer.size() - 1;
        }
    }
    return false;
}

bool InputMotionDetector::checkButtonSequence(const std::vector<int>& sequence, float maxTime) {
    if (sequence.empty() || m_buttonBuffer.size() < sequence.size()) return false;

    float startTime = m_buttonBuffer[m_buttonBuffer.size() - sequence.size()].first;
    if (m_currentTime - startTime > maxTime) return false;
    // le dernier bouton doit venir d'être pressé (sinon la suite reste "vraie" jusqu'à la purge)
    if (m_currentTime - m_buttonBuffer.back().first > kButtonLeniency) return false;

    for (size_t i = 0; i < sequence.size(); i++) {
        if (m_buttonBuffer[m_buttonBuffer.size() - sequence.size() + i].second != sequence[i]) {
            return false;
        }
    }
    return true;
}

bool InputMotionDetector::buttonJustPressed(const std::vector<int>& buttons) const {
    for (auto it = m_buttonBuffer.rbegin(); it != m_buttonBuffer.rend(); ++it) {
        if (m_currentTime - it->first > kButtonLeniency) break;
        if (buttons.empty() || std::find(buttons.begin(), buttons.end(), it->second) != buttons.end()) return true;
    }
    return false;
}

// Charge : maintenir directions[0] (4, 2...) au moins chargeTime, puis directions[1] (6, 8...).
// Sans directions[1], la charge suffit dès qu'elle est assez longue.
bool InputMotionDetector::checkCharge(const MotionInput& motion) {
    if (!motion.requiresCharge) return false;

    const int chargeDir = motion.directions.empty() ? 4 : motion.directions[0];
    const int c = compOf(chargeDir);
    const int cur = m_currentDir;

    float charged = m_chargeTime[c];
    if (charged <= 0.f && m_currentTime - m_chargeSavedAt[c] <= motion.maxTime) charged = m_chargeSaved[c];
    if (charged < motion.chargeTime) return false;

    if (motion.directions.size() > 1) {
        return dirMatches(cur, motion.directions[1]) && !dirHasComp(cur, c);
    }
    return dirHasComp(cur, c);
}

bool InputMotionDetector::checkHold(const MotionInput& motion) {
    if (!motion.requiresHold || motion.buttons.empty()) return false;
    const int id = motion.buttons[0];
    auto it = m_buttonHeldSince.find(id);
    if (it == m_buttonHeldSince.end() || m_holdFired.count(id)) return false;
    return m_currentTime - it->second >= motion.holdTime;
}

void InputMotionDetector::refreshWindow() {
    m_window = m_bufferTime;
    for (const auto& m : m_motions) m_window = std::max(m_window, m.maxTime);
}

void InputMotionDetector::addMotion(const MotionInput& motion) {
    m_motions.push_back(motion);
    std::stable_sort(m_motions.begin(), m_motions.end(),
        [](const MotionInput& a, const MotionInput& b) { return a.priority > b.priority; });
    refreshWindow();
}

void InputMotionDetector::removeMotion(const std::string& moveId) {
    auto it = std::remove_if(m_motions.begin(), m_motions.end(),
        [&moveId](const MotionInput& m) { return m.resultMoveId == moveId; });
    m_motions.erase(it, m_motions.end());
    refreshWindow();
}

void InputMotionDetector::clearMotions() {
    m_motions.clear();
    refreshWindow();
}

void InputMotionDetector::setBufferTime(float seconds) {
    m_bufferTime = seconds;
    refreshWindow();
}

void InputMotionDetector::consume() {
    m_directionBuffer.clear();
    m_buttonBuffer.clear();
    for (int c = 0; c < 4; c++) { m_chargeTime[c] = 0.f; m_chargeSaved[c] = 0.f; m_chargeSavedAt[c] = -1e9f; }
}

std::string InputMotionDetector::detectMotion(float dt) {
    if (!m_input) return "";

    updateBuffers(dt);

    for (const auto& motion : m_motions) {
        bool matched = false;

        switch (motion.type) {
            case InputMotionType::DirectionSequence:
                if (motion.buttons.empty()) matched = checkDirectionSequence(motion.directions, motion.maxTime, true);
                else matched = buttonJustPressed(motion.buttons) &&
                               checkDirectionSequence(motion.directions, motion.maxTime, false);   // ex : 236 + poing
                break;
            case InputMotionType::ButtonSequence:
                matched = checkButtonSequence(motion.buttons, motion.maxTime);
                break;
            case InputMotionType::Charge:
                matched = checkCharge(motion) && (motion.buttons.empty() || buttonJustPressed(motion.buttons));
                break;
            case InputMotionType::Hold:
                matched = checkHold(motion);
                if (matched) m_holdFired.insert(motion.buttons[0]);
                break;
            case InputMotionType::Tap:
                matched = buttonJustPressed(motion.buttons);
                break;
            case InputMotionType::DoubleTap:
                if (motion.directions.size() == 1) matched = checkDirectionSequence({motion.directions[0], 5, motion.directions[0]}, motion.maxTime, true);
                else if (motion.buttons.size() == 1) matched = checkButtonSequence({motion.buttons[0], motion.buttons[0]}, motion.maxTime);
                break;
            default:
                break;
        }

        if (matched) {
            consume();   // sinon la même motion se redéclenche à chaque frame jusqu'à la purge du buffer
            return motion.resultMoveId;
        }
    }

    return "";
}

void InputMotionDetector::reset() {
    consume();
    m_buttonHeldSince.clear();
    m_holdFired.clear();
    m_currentTime = 0.f;
}

// =========================================================
// FIGHTING HUD IMPLEMENTATION (comme Weather)
// =========================================================

FightingHUD::FightingHUD()
    : m_p1Name(getDummyFont()),
      m_p2Name(getDummyFont()),
      m_timerText(getDummyFont()),
      m_roundText(getDummyFont()),
      m_comboText(getDummyFont()),
      m_hitEffectText(getDummyFont()) {

    m_p1HealthBar.setFillColor(sf::Color(50, 50, 50));
    m_p1HealthBar.setOutlineThickness(2);
    m_p1HealthBar.setOutlineColor(sf::Color::Black);
    m_p1HealthFill.setFillColor(sf::Color(0, 200, 0));

    m_p2HealthBar.setFillColor(sf::Color(50, 50, 50));
    m_p2HealthBar.setOutlineThickness(2);
    m_p2HealthBar.setOutlineColor(sf::Color::Black);
    m_p2HealthFill.setFillColor(sf::Color(0, 200, 0));

    m_p1MeterBar.setFillColor(sf::Color(30, 30, 50));
    m_p1MeterFill.setFillColor(sf::Color(0, 100, 255));
    m_p2MeterBar.setFillColor(sf::Color(30, 30, 50));
    m_p2MeterFill.setFillColor(sf::Color(0, 100, 255));

    m_p1Name.setString("");
    m_p2Name.setString("");
    m_timerText.setString("00.0");
    m_roundText.setString("ROUND 1 / 3");
    m_comboText.setString("");
    m_hitEffectText.setString("");

    m_timerText.setFillColor(sf::Color::White);
    m_timerText.setCharacterSize(36);
    m_roundText.setFillColor(sf::Color::Yellow);
    m_roundText.setCharacterSize(24);
    m_comboText.setFillColor(sf::Color::Yellow);
    m_comboText.setCharacterSize(28);
    m_hitEffectText.setFillColor(sf::Color::Yellow);
    m_hitEffectText.setCharacterSize(20);
}

void FightingHUD::setFont(const sf::Font& font) {
    m_font = font;
    m_p1Name.setFont(font);
    m_p2Name.setFont(font);
    m_timerText.setFont(font);
    m_roundText.setFont(font);
    m_comboText.setFont(font);
    m_hitEffectText.setFont(font);
}

void FightingHUD::setPosition(const sf::Vector2f& pos) {
    m_pos = pos;
    if (m_size.x > 0.f) setSize(m_size);   // avant : ne faisait rien
}

void FightingHUD::setSize(const sf::Vector2f& size) {
    m_size = size;
    float barWidth = size.x * 0.4f;
    float barHeight = 30.f;
    float meterHeight = 15.f;
    m_barWidth = barWidth;
    const sf::Vector2f o = m_pos;

    m_p1HealthBar.setSize({barWidth, barHeight});
    m_p1HealthFill.setSize({barWidth, barHeight});
    m_p2HealthBar.setSize({barWidth, barHeight});
    m_p2HealthFill.setSize({barWidth, barHeight});

    m_p1MeterBar.setSize({barWidth, meterHeight});
    m_p1MeterFill.setSize({barWidth, meterHeight});
    m_p2MeterBar.setSize({barWidth, meterHeight});
    m_p2MeterFill.setSize({barWidth, meterHeight});

    float centerX = size.x / 2.f;

    m_p1HealthBar.setPosition({o.x + centerX - barWidth - 20, o.y + 20});
    m_p1HealthFill.setPosition({o.x + centerX - barWidth - 20, o.y + 20});
    m_p2HealthBar.setPosition({o.x + centerX + 20, o.y + 20});
    m_p2HealthFill.setPosition({o.x + centerX + 20, o.y + 20});

    m_p1MeterBar.setPosition({o.x + centerX - barWidth - 20, o.y + 20 + barHeight + 5});
    m_p1MeterFill.setPosition({o.x + centerX - barWidth - 20, o.y + 20 + barHeight + 5});
    m_p2MeterBar.setPosition({o.x + centerX + 20, o.y + 20 + barHeight + 5});
    m_p2MeterFill.setPosition({o.x + centerX + 20, o.y + 20 + barHeight + 5});

    m_p1Name.setPosition({o.x + centerX - barWidth - 20, o.y + 10});
    m_p2Name.setPosition({o.x + centerX + 20, o.y + 10});

    sf::FloatRect timerBounds = m_timerText.getLocalBounds();
    m_timerText.setOrigin({timerBounds.size.x / 2.f, timerBounds.size.y / 2.f});
    m_timerText.setPosition({o.x + centerX, o.y + 35});

    m_roundText.setPosition({o.x + centerX - 30, o.y + 80});
    m_comboText.setPosition({o.x + centerX, o.y + size.y - 100});
    m_hitEffectText.setPosition({o.x + centerX, o.y + size.y - 150});
}

// Avant : la taille était multipliée par le pourcentage À CHAQUE appel (la barre fondait vers 0).
// P1 se vide vers le centre (ancré à droite), P2 vers l'extérieur.
void FightingHUD::updateHealth(FighterComponent& p1, FighterComponent& p2) {
    float p1Percent = std::clamp(p1.getHealthPercent(), 0.f, 1.f);
    float p2Percent = std::clamp(p2.getHealthPercent(), 0.f, 1.f);

    const float h = m_p1HealthBar.getSize().y;
    m_p1HealthFill.setSize({m_barWidth * p1Percent, h});
    m_p1HealthFill.setPosition({m_p1HealthBar.getPosition().x + m_barWidth * (1.f - p1Percent), m_p1HealthBar.getPosition().y});
    m_p2HealthFill.setSize({m_barWidth * p2Percent, h});
    m_p2HealthFill.setPosition(m_p2HealthBar.getPosition());

    m_p1Name.setString(p1.getCharacterData().displayName);
    m_p2Name.setString(p2.getCharacterData().displayName);

    auto colorFor = [](float p) {
        if (p < 0.25f) return sf::Color(200, 0, 0);
        if (p < 0.5f) return sf::Color(200, 150, 0);
        return sf::Color(0, 200, 0);
    };
    m_p1HealthFill.setFillColor(colorFor(p1Percent));
    m_p2HealthFill.setFillColor(colorFor(p2Percent));
}

void FightingHUD::updateMeter(FighterComponent& p1, FighterComponent& p2) {
    float p1Percent = std::clamp(p1.getMeterPercent(), 0.f, 1.f);
    float p2Percent = std::clamp(p2.getMeterPercent(), 0.f, 1.f);

    const float h = m_p1MeterBar.getSize().y;
    m_p1MeterFill.setSize({m_barWidth * p1Percent, h});
    m_p2MeterFill.setSize({m_barWidth * p2Percent, h});
}

void FightingHUD::updateTimer(float time) {
    time = std::max(0.f, time);
    int seconds = static_cast<int>(time);
    int tenths = static_cast<int>((time - seconds) * 10);
    m_timerText.setString(std::to_string(seconds) + "." + std::to_string(tenths));
    sf::FloatRect bounds = m_timerText.getLocalBounds();
    m_timerText.setOrigin({bounds.size.x / 2.f, bounds.size.y / 2.f});
}

void FightingHUD::updateRound(int round, int maxRounds) {
    m_roundText.setString("ROUND " + std::to_string(round) + " / " + std::to_string(maxRounds));
}

void FightingHUD::showCombo(int count) {
    m_comboCount = count;
    m_comboTimer = 1.f;
    m_comboText.setString(std::to_string(count) + " HIT COMBO!");
}

void FightingHUD::showHitEffect(const std::string& effect, const sf::Color& color) {
    m_hitEffectLabel = effect;
    m_hitEffectTimer = 0.5f;
    m_hitEffectText.setString(effect);
    m_hitEffectText.setFillColor(color);

    sf::FloatRect bounds = m_hitEffectText.getLocalBounds();
    m_hitEffectText.setOrigin({bounds.size.x / 2.f, bounds.size.y / 2.f});
}

void FightingHUD::update(float dt) {
    if (m_comboTimer > 0) {
        m_comboTimer -= dt;
        if (m_comboTimer <= 0) {
            m_comboText.setString("");
        }
    }

    if (m_hitEffectTimer > 0) {
        m_hitEffectTimer -= dt;
        float alpha = m_hitEffectTimer / 0.5f;
        uint8_t a = static_cast<uint8_t>(alpha * 255);
        sf::Color color = m_hitEffectText.getFillColor();
        color.a = a;
        m_hitEffectText.setFillColor(color);

        if (m_hitEffectTimer <= 0) {
            m_hitEffectText.setString("");
        }
    }
}

void FightingHUD::render(sf::RenderWindow& window) {
    if (m_font.getInfo().family.empty()) return;

    window.draw(m_p1HealthBar);
    window.draw(m_p1HealthFill);
    window.draw(m_p2HealthBar);
    window.draw(m_p2HealthFill);

    window.draw(m_p1MeterBar);
    window.draw(m_p1MeterFill);
    window.draw(m_p2MeterBar);
    window.draw(m_p2MeterFill);

    window.draw(m_p1Name);
    window.draw(m_p2Name);
    window.draw(m_timerText);
    window.draw(m_roundText);

    if (m_comboTimer > 0) {
        window.draw(m_comboText);
    }
    if (m_hitEffectTimer > 0) {
        window.draw(m_hitEffectText);
    }
}

} // namespace Fighting
} // namespace win