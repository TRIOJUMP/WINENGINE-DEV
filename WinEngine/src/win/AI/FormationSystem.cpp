// win/AI/FormationSystem.cpp
#include <win/AI/FormationSystem.hpp>
#include <win/Utils/Logger.hpp>
#include <algorithm>
#include <cmath>

namespace win {
namespace AI {

// =========================================================
// FORMATION IMPLEMENTATION
// =========================================================

Formation::Formation(const std::string& id, Entity* leader, const FormationConfig& config)
    : m_id(id), m_config(config), m_leader(leader) {
    m_type = config.type;
    m_center = leader ? leader->getPosition() : sf::Vector2f{0,0};
    updateSlots();
    WIN_LOG_INFO("Formation created: " + id + " with leader: " + (leader ? leader->getName() : "None"));
}

Formation::~Formation() {
    clearMembers();
    WIN_LOG_INFO("Formation destroyed: " + m_id);
}

void Formation::updateSlots() {
    m_slots.clear();

    if (m_config.customPosition) {
        for (int i = 0; i < (int)m_members.size() + 1; i++) {
            sf::Vector2f offset = m_config.customPosition(i, (int)m_members.size() + 1, m_config);
            m_slots.emplace_back(offset, FormationRole::Damage, i);
        }
        return;
    }

    switch (m_type) {
        case FormationType::Line: {
            int total = (int)m_members.size() + 1;
            int start = -total / 2;
            for (int i = 0; i < total; i++) {
                float x = (start + i) * m_config.spacing;
                m_slots.emplace_back(sf::Vector2f{x, 0.f}, FormationRole::Damage, i);
            }
            break;
        }

        case FormationType::Column: {
            int total = (int)m_members.size() + 1;
            int start = -total / 2;
            for (int i = 0; i < total; i++) {
                float y = (start + i) * m_config.spacing;
                m_slots.emplace_back(sf::Vector2f{0.f, y}, FormationRole::Damage, i);
            }
            break;
        }

        case FormationType::Square: {
            int perSide = (int)std::ceil(std::sqrt(m_members.size() + 1));
            int idx = 0;
            for (int row = 0; row < perSide; row++) {
                for (int col = 0; col < perSide; col++) {
                    if (idx >= (int)m_members.size() + 1) break;
                    float x = (col - perSide/2.f) * m_config.spacing;
                    float y = (row - perSide/2.f) * m_config.spacing;
                    m_slots.emplace_back(sf::Vector2f{x, y}, FormationRole::Damage, idx++);
                }
            }
            break;
        }

        case FormationType::Circle: {
            int total = (int)m_members.size() + 1;
            for (int i = 0; i < total; i++) {
                float angle = (2.f * 3.14159f * i) / total;
                float x = std::cos(angle) * m_config.circleRadius;
                float y = std::sin(angle) * m_config.circleRadius;
                m_slots.emplace_back(sf::Vector2f{x, y}, FormationRole::Damage, i);
            }
            break;
        }

        case FormationType::Wedge: {
            // V symetrique derriere le leader (pointe = leader a {0, 0})
            int total = (int)m_members.size() + 1;
            float halfAngle = m_config.wedgeAngle * 3.14159265f / 180.f;
            for (int i = 0; i < total; i++) {
                int rank = (i / 2) + 1;
                float side = (i % 2 == 0) ? -1.f : 1.f;
                float dist = m_config.spacing * rank;
                float x = side * std::sin(halfAngle) * dist;
                float y = std::cos(halfAngle) * dist;
                m_slots.emplace_back(sf::Vector2f{x, y}, FormationRole::Damage, i);
            }
            break;
        }

        case FormationType::Arrow: {
            // Fleche : pointe devant le leader, deux ailes en V, hampe centrale derriere
            int total = (int)m_members.size() + 1;
            float halfAngle = m_config.wedgeAngle * 3.14159265f / 180.f;
            int idx = 0;
            // Pointe devant le leader
            if (idx < total) {
                m_slots.emplace_back(sf::Vector2f{0.f, -m_config.spacing}, FormationRole::Tank, idx++);
            }
            // Deux ailes en V de part et d'autre (jusqu'a 4 membres d'aile ou 2/3 du groupe)
            int wingPairs = std::max(1, (total - 1) / 3);
            for (int r = 1; r <= wingPairs && idx < total; r++) {
                float dist = m_config.spacing * r;
                float wx = std::sin(halfAngle) * dist;
                float wy = std::cos(halfAngle) * dist - m_config.spacing * 0.25f;
                m_slots.emplace_back(sf::Vector2f{-wx, wy}, FormationRole::Damage, idx++);
                if (idx < total) {
                    m_slots.emplace_back(sf::Vector2f{wx, wy}, FormationRole::Damage, idx++);
                }
            }
            // Hampe centrale derriere le leader
            int shaftRank = 1;
            while (idx < total) {
                m_slots.emplace_back(sf::Vector2f{0.f, m_config.spacing * shaftRank}, FormationRole::Support, idx++);
                shaftRank++;
            }
            break;
        }

        case FormationType::ShieldWall: {
            int total = (int)m_members.size() + 1;
            int start = -total / 2;
            for (int i = 0; i < total; i++) {
                float x = (start + i) * m_config.spacing;
                m_slots.emplace_back(sf::Vector2f{x, -m_config.spacing}, FormationRole::Tank, i);
            }
            break;
        }

        case FormationType::Scatter: {
            // Dispersion deterministe (spirale angle d'or) sans scintillement
            int total = (int)m_members.size() + 1;
            const float goldenAngle = 2.39996323f; // ~137.508 deg
            for (int i = 0; i < total; i++) {
                float angle = i * goldenAngle;
                float r = m_config.spacing * (0.9f + 0.55f * std::sqrt(static_cast<float>(i + 1)));
                float x = std::cos(angle) * r;
                float y = std::sin(angle) * r;
                m_slots.emplace_back(sf::Vector2f{x, y}, FormationRole::Ranger, i);
            }
            break;
        }

        case FormationType::Flanking: {
            // Deux colonnes paralleles sur les flancs gauche et droit
            int total = (int)m_members.size() + 1;
            int perSide = (total + 1) / 2;
            float flankOffset = m_config.spacing * 2.0f;
            for (int i = 0; i < total; i++) {
                float side = (i % 2 == 0) ? -1.f : 1.f;
                int rank = i / 2;
                float y = (rank - (perSide - 1) * 0.5f) * m_config.spacing;
                m_slots.emplace_back(sf::Vector2f{side * flankOffset, y}, FormationRole::Flanker, i);
            }
            break;
        }

        case FormationType::Custom:
        default: {
            // Fallback sur une ligne si Custom sans callback
            int total = (int)m_members.size() + 1;
            int start = -total / 2;
            for (int i = 0; i < total; i++) {
                float x = (start + i) * m_config.spacing;
                m_slots.emplace_back(sf::Vector2f{x, 0.f}, FormationRole::Damage, i);
            }
            break;
        }
    }

    if (m_config.autoAssignRoles) {
        assignRoles();
    }

    for (auto& pair : m_members) {
        int idx = pair.second.slotIndex;
        if (idx >= 0 && idx < (int)m_slots.size()) {
            m_slots[idx].occupied = true;
        }
    }
}

void Formation::assignRoles() {
    // Trie une liste d'indices pour conserver l'ordre geometrique des slots
    std::vector<size_t> order(m_slots.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;

    std::sort(order.begin(), order.end(),
        [this](size_t a, size_t b) {
            return m_slots[a].offset.y < m_slots[b].offset.y;
        });

    for (size_t rank = 0; rank < order.size(); ++rank) {
        size_t idx = order[rank];
        if (rank == 0) m_slots[idx].role = FormationRole::Leader;
        else if (rank < order.size() / 3) m_slots[idx].role = FormationRole::Tank;
        else if (rank > order.size() * 2 / 3) m_slots[idx].role = FormationRole::Healer;
        else m_slots[idx].role = FormationRole::Damage;
    }
}

void Formation::sortMembersByPriority() {
    std::sort(m_memberList.begin(), m_memberList.end(),
        [this](Entity* a, Entity* b) {
            auto itA = m_members.find(a);
            auto itB = m_members.find(b);
            if (itA == m_members.end() || itB == m_members.end()) return false;
            return itA->second.slotIndex < itB->second.slotIndex;
        });
}

sf::Vector2f Formation::getWorldPosition(const sf::Vector2f& localOffset) const {
    if (!m_leader) return localOffset;

    sf::Vector2f leaderPos = m_leader->getPosition();
    if (m_config.rotateWithLeader) {
        float rad = m_rotation * 3.14159f / 180.f;
        float cosR = std::cos(rad);
        float sinR = std::sin(rad);
        return sf::Vector2f(
            leaderPos.x + localOffset.x * cosR - localOffset.y * sinR,
            leaderPos.y + localOffset.x * sinR + localOffset.y * cosR
        );
    }
    return leaderPos + localOffset;
}

bool Formation::addMember(Entity* entity, FormationRole role) {
    if (!entity || m_members.find(entity) != m_members.end()) return false;

    auto assignToSlot = [&](int idx) {
        m_slots[idx].occupied = true;
        m_slots[idx].role = role;

        FormationMember member;
        member.entity = entity;
        member.slotIndex = idx;
        member.currentPosition = entity->getPosition();
        member.targetPosition = getWorldPosition(m_slots[idx].offset);
        member.moving = true;

        m_members[entity] = member;
        m_memberList.push_back(entity);

        sortMembersByPriority();

        if (m_onFormationChanged) m_onFormationChanged(*this);
        WIN_LOG_INFO("Member added to formation " + m_id + ": " + entity->getName());
    };

    for (size_t i = 0; i < m_slots.size(); ++i) {
        if (!m_slots[i].occupied) {
            assignToSlot((int)i);
            return true;
        }
    }

    // Ajouter un nouveau slot sans perdre les occupations existantes
    int newIdx = (int)m_slots.size();
    sf::Vector2f offset = m_slots.empty() ? sf::Vector2f{0.f, 0.f}
                                          : m_slots.back().offset + sf::Vector2f{m_config.spacing, 0.f};
    m_slots.emplace_back(offset, role, newIdx);
    assignToSlot(newIdx);
    return true;
}

bool Formation::removeMember(Entity* entity) {
    auto it = m_members.find(entity);
    if (it == m_members.end()) return false;

    int slotIdx = it->second.slotIndex;
    if (slotIdx >= 0 && slotIdx < (int)m_slots.size()) {
        m_slots[slotIdx].occupied = false;
    }

    m_members.erase(it);
    m_memberList.erase(std::remove(m_memberList.begin(), m_memberList.end(), entity), m_memberList.end());

    if (m_onFormationChanged) m_onFormationChanged(*this);
    WIN_LOG_INFO("Member removed from formation " + m_id + ": " + entity->getName());
    return true;
}

bool Formation::hasMember(Entity* entity) const {
    return m_members.find(entity) != m_members.end();
}

void Formation::clearMembers() {
    for (auto& pair : m_members) {
        int slotIdx = pair.second.slotIndex;
        if (slotIdx >= 0 && slotIdx < (int)m_slots.size()) {
            m_slots[slotIdx].occupied = false;
        }
    }
    m_members.clear();
    m_memberList.clear();
    if (m_onFormationChanged) m_onFormationChanged(*this);
}

void Formation::setConfig(const FormationConfig& config) {
    m_config = config;
    m_type = config.type;
    updateSlots();
    if (m_onFormationChanged) m_onFormationChanged(*this);
}

void Formation::setType(FormationType type) {
    m_type = type;
    m_config.type = type;
    updateSlots();
    if (m_onFormationChanged) m_onFormationChanged(*this);
}

void Formation::setSpacing(float spacing) {
    m_config.spacing = spacing;
    updateSlots();
    if (m_onFormationChanged) m_onFormationChanged(*this);
}

void Formation::setRotation(float rotation) {
    m_targetRotation = rotation;
    float diff = std::fmod(m_targetRotation - m_rotation, 360.f);
    if (diff > 180.f) diff -= 360.f;
    if (diff < -180.f) diff += 360.f;
    m_rotation += diff * 0.1f;
}

void Formation::setActive(bool active) {
    m_active = active;
}

void Formation::updateMemberPosition(FormationMember& member, float dt) {
    (void)dt;
    if (!member.entity) return;
    if (member.slotIndex < 0 || member.slotIndex >= (int)m_slots.size()) return;

    member.targetPosition = getWorldPosition(m_slots[member.slotIndex].offset);
    sf::Vector2f currentPos = member.entity->getPosition();
    sf::Vector2f delta = member.targetPosition - currentPos;
    float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);

    if (distance < 5.f) {
        member.entity->setPosition(member.targetPosition);
        member.entity->setVelocity({0.f, 0.f});
        member.moving = false;
        if (m_onMemberMoved) m_onMemberMoved(member.entity, member.targetPosition);
    } else {
        sf::Vector2f direction = delta / distance;
        float speed = m_config.moveSpeed;
        member.entity->setVelocity(direction * speed);
        member.moving = true;
    }

    member.currentPosition = member.entity->getPosition();
}

void Formation::update(float dt) {
    if (!m_active || !m_leader) return;

    m_center = m_leader->getPosition();

    setRotation(m_targetRotation);

    for (auto& pair : m_members) {
        updateMemberPosition(pair.second, dt);
    }

    m_updateTimer += dt;
    if (m_updateTimer >= m_config.formationUpdateRate) {
        m_updateTimer = 0.f;
        updateFormation();
    }
}

void Formation::updateFormation() {
    if (!m_leader) return;

    for (auto& pair : m_members) {
        if (pair.second.slotIndex >= 0 && pair.second.slotIndex < (int)m_slots.size()) {
            pair.second.targetPosition = getWorldPosition(m_slots[pair.second.slotIndex].offset);
        }
    }

    if (m_onFormationChanged) m_onFormationChanged(*this);
}

void Formation::moveTo(const sf::Vector2f& target, float speed) {
    if (!m_leader) return;
    if (speed > 0) m_config.moveSpeed = speed;

    sf::Vector2f delta = target - m_leader->getPosition();
    float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);
    if (distance > 0) {
        sf::Vector2f direction = delta / distance;
        m_leader->setVelocity(direction * m_config.moveSpeed);
    }
}

void Formation::rotateTo(float angle, float speed) {
    m_targetRotation = angle;
    if (speed > 0) m_config.rotationSpeed = speed;
}

// =========================================================
// FORMATION MANAGER IMPLEMENTATION
// =========================================================

FormationManager::FormationManager() {
    initPresets();
    WIN_LOG_INFO("FormationManager created");
}

FormationManager::~FormationManager() {
    clear();
    WIN_LOG_INFO("FormationManager destroyed");
}

void FormationManager::initPresets() {
    // Line
    m_presets[0].type = FormationType::Line;
    m_presets[0].spacing = 50.f;

    // Column
    m_presets[1].type = FormationType::Column;
    m_presets[1].spacing = 60.f;

    // Square
    m_presets[2].type = FormationType::Square;
    m_presets[2].spacing = 55.f;

    // Circle
    m_presets[3].type = FormationType::Circle;
    m_presets[3].circleRadius = 120.f;

    // Wedge
    m_presets[4].type = FormationType::Wedge;
    m_presets[4].spacing = 60.f;
    m_presets[4].wedgeAngle = 45.f;

    // ShieldWall
    m_presets[5].type = FormationType::ShieldWall;
    m_presets[5].spacing = 40.f;
}

void FormationManager::setEntityManager(EntityManager& manager) {
    m_entityManager = &manager;
}

void FormationManager::setPathfinder(Pathfinder& pathfinder) {
    m_pathfinder = &pathfinder;
}

void FormationManager::setTimerManager(TimerManager& timer) {
    m_timer = &timer;
}

void FormationManager::setEventBus(EventBus& bus) {
    m_eventBus = &bus;
}

Formation* FormationManager::createFormation(const std::string& id, Entity* leader, const FormationConfig& config) {
    if (m_formations.find(id) != m_formations.end()) {
        WIN_LOG_ERROR("Formation already exists: " + id);
        return nullptr;
    }

    auto formation = std::make_unique<Formation>(id, leader, config);
    Formation* ptr = formation.get();
    m_formations[id] = std::move(formation);

    if (leader) {
        m_entityToFormation[leader] = id;
    }

    if (m_onFormationCreated) m_onFormationCreated(*ptr);
    WIN_LOG_INFO("Formation created: " + id);
    return ptr;
}

void FormationManager::destroyFormation(const std::string& id) {
    auto it = m_formations.find(id);
    if (it == m_formations.end()) return;

    if (m_onFormationDestroyed) m_onFormationDestroyed(*it->second);

    // Correction: utiliser getMembers() au lieu de getMembersMap()
    for (auto* member : it->second->getMembers()) {
        m_entityToFormation.erase(member);
    }
    if (it->second->getLeader()) {
        m_entityToFormation.erase(it->second->getLeader());
    }

    m_formations.erase(it);
    WIN_LOG_INFO("Formation destroyed: " + id);
}

void FormationManager::destroyFormation(Formation* formation) {
    if (formation) {
        destroyFormation(formation->getId());
    }
}

Formation* FormationManager::getFormation(const std::string& id) {
    auto it = m_formations.find(id);
    return it != m_formations.end() ? it->second.get() : nullptr;
}

Formation* FormationManager::getFormationByEntity(Entity* entity) {
    auto it = m_entityToFormation.find(entity);
    if (it != m_entityToFormation.end()) {
        return getFormation(it->second);
    }
    return nullptr;
}

bool FormationManager::hasFormation(const std::string& id) const {
    return m_formations.find(id) != m_formations.end();
}

void FormationManager::clear() {
    m_formations.clear();
    m_entityToFormation.clear();
}

bool FormationManager::addToFormation(const std::string& formationId, Entity* entity, FormationRole role) {
    Formation* formation = getFormation(formationId);
    return addToFormation(formation, entity, role);
}

bool FormationManager::addToFormation(Formation* formation, Entity* entity, FormationRole role) {
    if (!formation || !entity) return false;

    if (formation->addMember(entity, role)) {
        m_entityToFormation[entity] = formation->getId();
        if (m_onMemberJoined) m_onMemberJoined(entity, *formation);
        return true;
    }
    return false;
}

bool FormationManager::removeFromFormation(Entity* entity) {
    auto it = m_entityToFormation.find(entity);
    if (it == m_entityToFormation.end()) return false;

    Formation* formation = getFormation(it->second);
    if (formation && formation->removeMember(entity)) {
        m_entityToFormation.erase(it);
        if (m_onMemberLeft) m_onMemberLeft(entity, *formation);
        return true;
    }
    return false;
}

bool FormationManager::isInFormation(Entity* entity) const {
    return m_entityToFormation.find(entity) != m_entityToFormation.end();
}

Formation* FormationManager::getFormationOf(Entity* entity) {
    return getFormationByEntity(entity);
}

Formation* FormationManager::createLine(const std::string& id, Entity* leader, float spacing) {
    FormationConfig config = getPreset(FormationType::Line);
    config.spacing = spacing;
    return createFormation(id, leader, config);
}

Formation* FormationManager::createColumn(const std::string& id, Entity* leader, float spacing) {
    FormationConfig config = getPreset(FormationType::Column);
    config.spacing = spacing;
    return createFormation(id, leader, config);
}

Formation* FormationManager::createSquare(const std::string& id, Entity* leader, float spacing) {
    FormationConfig config = getPreset(FormationType::Square);
    config.spacing = spacing;
    return createFormation(id, leader, config);
}

Formation* FormationManager::createCircle(const std::string& id, Entity* leader, float radius) {
    FormationConfig config = getPreset(FormationType::Circle);
    config.circleRadius = radius;
    return createFormation(id, leader, config);
}

Formation* FormationManager::createWedge(const std::string& id, Entity* leader, float spacing, float angle) {
    FormationConfig config = getPreset(FormationType::Wedge);
    config.spacing = spacing;
    config.wedgeAngle = angle;
    return createFormation(id, leader, config);
}

Formation* FormationManager::createShieldWall(const std::string& id, Entity* leader, float spacing) {
    FormationConfig config = getPreset(FormationType::ShieldWall);
    config.spacing = spacing;
    return createFormation(id, leader, config);
}

void FormationManager::moveFormation(const std::string& id, const sf::Vector2f& target, float speed) {
    Formation* formation = getFormation(id);
    if (formation) {
        formation->moveTo(target, speed);
    }
}

void FormationManager::moveFormation(Formation* formation, const sf::Vector2f& target, float speed) {
    if (formation) {
        formation->moveTo(target, speed);
    }
}

void FormationManager::rotateFormation(const std::string& id, float angle, float speed) {
    Formation* formation = getFormation(id);
    if (formation) {
        formation->rotateTo(angle, speed);
    }
}

void FormationManager::stopFormation(const std::string& id) {
    Formation* formation = getFormation(id);
    if (formation && formation->getLeader()) {
        formation->getLeader()->setVelocity({0,0});
        // Correction: utiliser getMembers() au lieu de getMembersMap()
        for (auto* member : formation->getMembers()) {
            if (member) member->setVelocity({0,0});
        }
    }
}

void FormationManager::stopAll() {
    for (auto& pair : m_formations) {
        stopFormation(pair.first);
    }
}

void FormationManager::setAutoFormation(bool enable, float radius) {
    m_autoFormation = enable;
    m_autoFormationRadius = radius;
}

void FormationManager::setGlobalUpdateRate(float rate) {
    m_globalUpdateRate = rate;
}

FormationConfig FormationManager::getPreset(FormationType type) const {
    int idx = static_cast<int>(type);
    if (idx >= 0 && idx < 6) {
        return m_presets[idx];
    }
    FormationConfig fallback;
    fallback.type = type;
    fallback.spacing = 55.f;
    fallback.wedgeAngle = 45.f;
    return fallback;
}

void FormationManager::setPreset(FormationType type, const FormationConfig& config) {
    int idx = static_cast<int>(type);
    if (idx >= 0 && idx < 6) {
        m_presets[idx] = config;
    }
}

void FormationManager::update(float dt) {
    for (auto& pair : m_formations) {
        pair.second->update(dt);
    }

    if (m_autoFormation) {
        m_globalTimer += dt;
        if (m_globalTimer >= m_globalUpdateRate) {
            m_globalTimer = 0.f;
            updateAutoFormation(dt);
        }
    }
}

void FormationManager::updateAutoFormation(float dt) {
    (void)dt;
}

void FormationManager::renderDebug(sf::RenderWindow& window) {
    for (auto& pair : m_formations) {
        Formation& formation = *pair.second;
        sf::Vector2f center = formation.getCenter();

        sf::CircleShape centerDot(5.f);
        centerDot.setOrigin({5.f,5.f});
        centerDot.setPosition(center);
        centerDot.setFillColor(sf::Color::Cyan);
        window.draw(centerDot);

        // Utiliser getMembers() pour la liste des membres
        for (auto* member : formation.getMembers()) {
            if (member) {
                // IMPORTANT : constructeur agr�gat avec accolades (SFML 3.1+)
                sf::Vertex line[] = {
                    sf::Vertex{center, sf::Color(100,100,255,100)},
                    sf::Vertex{member->getPosition(), sf::Color(100,100,255,100)}
                };
                window.draw(line, 2, sf::PrimitiveType::Lines);

                // Utiliser getMembersMap() pour acc�der aux donn�es suppl�mentaires
                const auto& membersMap = formation.getMembersMap();
                auto it = membersMap.find(member);
                if (it != membersMap.end()) {
                    sf::CircleShape targetDot(3.f);
                    targetDot.setOrigin({3.f,3.f});
                    targetDot.setPosition(it->second.targetPosition);
                    targetDot.setFillColor(sf::Color::Yellow);
                    window.draw(targetDot);
                }
            }
        }
    }
}

void FormationManager::printStats() const {
    WIN_LOG_INFO("=== FormationManager Stats ===");
    WIN_LOG_INFO("Formations: " + std::to_string(m_formations.size()));
    WIN_LOG_INFO("Total members: " + std::to_string(getTotalMembers()));
    WIN_LOG_INFO("Auto formation: " + std::string(m_autoFormation ? "Enabled" : "Disabled"));
    WIN_LOG_INFO("==============================");
}

size_t FormationManager::getTotalMembers() const {
    size_t total = 0;
    for (auto& pair : m_formations) {
        total += pair.second->getMemberCount();
    }
    return total;
}

} // namespace AI
} // namespace win