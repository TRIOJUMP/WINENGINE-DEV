#include "FightingCharacterDocumentModel.hpp"

#include <algorithm>
#include <cmath>

namespace win::tools::qt {
namespace {

bool setError(std::string* error, const std::string& message) {
    if (error) *error = message;
    return false;
}

std::vector<win::Fighting::FighterCollider>* colliderList(
    win::Fighting::MoveData& move, win::Fighting::HitboxType type) {
    using win::Fighting::HitboxType;
    if (type == HitboxType::Hitbox) return &move.hitboxes;
    if (type == HitboxType::Hurtbox) return &move.hurtboxes;
    if (type == HitboxType::Pushbox) return &move.pushboxes;
    return nullptr;
}

const char* colliderPrefix(win::Fighting::HitboxType type) {
    using win::Fighting::HitboxType;
    if (type == HitboxType::Hitbox) return "hitbox_";
    if (type == HitboxType::Hurtbox) return "hurtbox_";
    return "pushbox_";
}

} // namespace

FightingCharacterDocumentModel::FightingCharacterDocumentModel() {
    createEmpty();
    m_dirty = false;
}

void FightingCharacterDocumentModel::createEmpty() {
    m_character = {};
    m_character.id = "character";
    m_character.name = "Character";
    m_character.displayName = "New Character";
    m_path.clear();
    m_dirty = true;
}

bool FightingCharacterDocumentModel::open(const std::filesystem::path& path,
                                          std::string* error) {
    win::Fighting::CharacterData loaded;
    if (!loaded.loadFromFile(path.string())) {
        return setError(error, "Could not load FightingCharacter JSON: " + path.string());
    }
    if (loaded.id.empty() || loaded.name.empty() || loaded.displayName.empty()) {
        return setError(error, "FightingCharacter JSON needs non-empty id, name, and displayName.");
    }
    m_character = std::move(loaded);
    m_path = path;
    m_dirty = false;
    return true;
}

bool FightingCharacterDocumentModel::save(std::string* error) {
    if (m_path.empty()) {
        return setError(error, "Save As is required for a new FightingCharacter.");
    }
    return saveAs(m_path, error);
}

bool FightingCharacterDocumentModel::saveAs(const std::filesystem::path& path,
                                            std::string* error) {
    if (path.empty()) return setError(error, "A FightingCharacter path is required.");
    if (m_character.id.empty() || m_character.name.empty() ||
        m_character.displayName.empty()) {
        return setError(error, "FightingCharacter id, name, and displayName are required.");
    }
    if (!m_character.saveToFile(path.string())) {
        return setError(error, "Could not save FightingCharacter JSON: " + path.string());
    }
    m_path = path;
    m_dirty = false;
    return true;
}

bool FightingCharacterDocumentModel::setIdentity(
    const std::string& id, const std::string& name, const std::string& displayName,
    const std::string& author, const std::string& description,
    const std::string& spriteSheet) {
    if (id.empty() || name.empty() || displayName.empty()) return false;
    if (m_character.id == id && m_character.name == name &&
        m_character.displayName == displayName && m_character.author == author &&
        m_character.description == description && m_character.spriteSheet == spriteSheet) {
        return true;
    }
    m_character.id = id;
    m_character.name = name;
    m_character.displayName = displayName;
    m_character.author = author;
    m_character.description = description;
    m_character.spriteSheet = spriteSheet;
    m_dirty = true;
    return true;
}

bool FightingCharacterDocumentModel::setStats(
    int health, float walkSpeed, float jumpSpeed, float gravity) {
    if (health <= 0 || !std::isfinite(walkSpeed) || !std::isfinite(jumpSpeed) ||
        !std::isfinite(gravity) || walkSpeed < 0.f || jumpSpeed < 0.f) return false;
    auto& stats = m_character.stats;
    if (stats.health == health && stats.maxHealth == health &&
        stats.walkSpeed == walkSpeed && stats.jumpSpeed == jumpSpeed &&
        stats.gravity == gravity) return true;
    stats.health = health;
    stats.maxHealth = health;
    stats.walkSpeed = walkSpeed;
    stats.jumpSpeed = jumpSpeed;
    stats.gravity = gravity;
    m_dirty = true;
    return true;
}

std::string FightingCharacterDocumentModel::addMove() {
    int suffix = 1;
    std::string id;
    do {
        id = "move_" + std::to_string(suffix++);
    } while (m_character.moves.find(id) != m_character.moves.end());
    win::Fighting::MoveData move;
    move.id = id;
    move.name = "New Move";
    move.displayName = "New Move";
    move.category = "normal";
    move.totalFrames = 30;
    move.startupFrames = 4;
    move.activeFrames = 3;
    move.recoveryFrames = 23;
    move.damage = 100;
    m_character.moves.emplace(id, std::move(move));
    m_dirty = true;
    return id;
}

bool FightingCharacterDocumentModel::removeMove(const std::string& moveId) {
    if (m_character.moves.erase(moveId) == 0) return false;
    m_dirty = true;
    return true;
}

bool FightingCharacterDocumentModel::setMove(
    const std::string& moveId, const win::Fighting::MoveData& move) {
    const auto it = m_character.moves.find(moveId);
    if (it == m_character.moves.end() || moveId.empty() ||
        move.startupFrames < 0 || move.activeFrames < 0 ||
        move.recoveryFrames < 0 || move.totalFrames < 0 ||
        move.damage < 0 || move.stun < 0 || move.blockStun < 0 ||
        !std::isfinite(move.moveSpeed)) return false;
    auto updated = move;
    updated.id = moveId;
    if (it->second.name == updated.name &&
        it->second.displayName == updated.displayName &&
        it->second.category == updated.category &&
        it->second.totalFrames == updated.totalFrames &&
        it->second.startupFrames == updated.startupFrames &&
        it->second.activeFrames == updated.activeFrames &&
        it->second.recoveryFrames == updated.recoveryFrames &&
        it->second.damage == updated.damage && it->second.stun == updated.stun &&
        it->second.blockStun == updated.blockStun &&
        it->second.animationId == updated.animationId &&
        it->second.startSound == updated.startSound &&
        it->second.hitSound == updated.hitSound &&
        it->second.startEffect == updated.startEffect &&
        it->second.hitEffect == updated.hitEffect &&
        it->second.canCancel == updated.canCancel &&
        it->second.cancelMoveId == updated.cancelMoveId) return true;
    it->second = std::move(updated);
    m_dirty = true;
    return true;
}

bool FightingCharacterDocumentModel::addCollider(
    const std::string& moveId, win::Fighting::HitboxType type) {
    const auto moveIt = m_character.moves.find(moveId);
    if (moveIt == m_character.moves.end()) return false;
    auto* list = colliderList(moveIt->second, type);
    if (!list) return false;
    win::Fighting::FighterCollider collider;
    collider.id = std::string(colliderPrefix(type)) + std::to_string(list->size() + 1);
    collider.type = type;
    collider.bounds = {{16.f, -48.f}, {24.f, 24.f}};
    collider.startFrame = moveIt->second.startupFrames;
    collider.endFrame = collider.startFrame + std::max(0, moveIt->second.activeFrames - 1);
    collider.damage = type == win::Fighting::HitboxType::Hitbox
        ? moveIt->second.damage : 0;
    list->push_back(std::move(collider));
    m_dirty = true;
    return true;
}

bool FightingCharacterDocumentModel::removeCollider(
    const std::string& moveId, win::Fighting::HitboxType type, std::size_t index) {
    const auto moveIt = m_character.moves.find(moveId);
    if (moveIt == m_character.moves.end()) return false;
    auto* list = colliderList(moveIt->second, type);
    if (!list || index >= list->size()) return false;
    list->erase(list->begin() + static_cast<std::ptrdiff_t>(index));
    m_dirty = true;
    return true;
}

bool FightingCharacterDocumentModel::setCollider(
    const std::string& moveId, win::Fighting::HitboxType type,
    std::size_t index, const win::Fighting::FighterCollider& collider) {
    const auto moveIt = m_character.moves.find(moveId);
    if (moveIt == m_character.moves.end()) return false;
    auto* list = colliderList(moveIt->second, type);
    if (!list || index >= list->size()) return false;
    const auto& bounds = collider.bounds;
    const float values[] = {bounds.position.x, bounds.position.y, bounds.size.x,
                            bounds.size.y, collider.offset.x, collider.offset.y};
    if (std::any_of(std::begin(values), std::end(values),
                    [](float value) { return !std::isfinite(value); }) ||
        bounds.size.x <= 0.f || bounds.size.y <= 0.f ||
        collider.startFrame < 0 || collider.endFrame < collider.startFrame ||
        collider.damage < 0) return false;
    (*list)[index] = collider;
    m_dirty = true;
    return true;
}

bool FightingCharacterDocumentModel::replaceFromJson(
    const nlohmann::json& json, std::string* error) {
    try {
        auto loaded = win::Fighting::CharacterData::fromJson(json);
        if (loaded.id.empty() || loaded.name.empty() || loaded.displayName.empty()) {
            return setError(error,
                "FightingCharacter id, name, and displayName are required.");
        }
        m_character = std::move(loaded);
        m_dirty = true;
        return true;
    } catch (const nlohmann::json::exception& exception) {
        return setError(error, "Invalid CharacterData JSON: " +
                               std::string(exception.what()));
    }
}

} // namespace win::tools::qt
