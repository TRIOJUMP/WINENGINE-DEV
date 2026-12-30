// win/AI/FormationSystem.hpp (corrigé)
#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <unordered_map>
#include <functional>
#include <memory>
#include <cmath>
#include <win/Entity/EntityManager.hpp>
#include <win/AI/Pathfinder.hpp>
#include <win/Core/TimerManager.hpp>
#include <win/Utils/EventBus.hpp>

namespace win {
namespace AI {

// =========================================================
// TYPES DE FORMATION
// =========================================================
enum class FormationType {
    Line,           // Ligne simple
    Column,         // Colonne
    Square,         // Carré
    Circle,         // Cercle
    Wedge,          // Coin (V)
    Arrow,          // Flèche
    ShieldWall,     // Mur de boucliers
    Scatter,        // Dispersion
    Flanking,       // Flanquement
    Custom
};

// =========================================================
// RÔLES DANS LA FORMATION
// =========================================================
enum class FormationRole {
    Leader,         // Chef (centre)
    Tank,           // Tank (devant)
    Damage,         // DPS (côtés)
    Healer,         // Soigneur (arrière)
    Flanker,        // Flanqueur (extérieur)
    Ranger,         // Tireur (distance)
    Support,        // Support (centre-arrière)
    Custom
};

// =========================================================
// POSITION DANS LA FORMATION
// =========================================================
struct FormationSlot {
    sf::Vector2f offset;
    FormationRole role = FormationRole::Damage;
    std::string entityId;
    bool occupied = false;    // bool AVANT int
    int priority = 0;         // int APRÈS bool

    FormationSlot() = default;
    FormationSlot(const sf::Vector2f& off, FormationRole r = FormationRole::Damage, int prio = 0)
        : offset(off), role(r), occupied(false), priority(prio) {}
};

// =========================================================
// CONFIGURATION D'UNE FORMATION
// =========================================================
struct FormationConfig {
    FormationType type = FormationType::Line;
    float spacing = 50.f;           // Distance entre entités
    float leaderOffset = 0.f;       // Décalage du leader
    bool rotateWithLeader = true;   // Rotation avec le leader
    bool autoAssignRoles = true;    // Assignation auto des rôles
    float maxDistance = 200.f;      // Distance max avant réorganisation

    // Paramètres spécifiques
    float circleRadius = 100.f;     // Pour Circle
    float wedgeAngle = 45.f;        // Pour Wedge (degrés)
    int columns = 2;                // Pour Square/Column

    // Mouvement
    float moveSpeed = 150.f;
    float rotationSpeed = 180.f;
    float formationUpdateRate = 0.2f; // Hz

    // Callback personnalisé
    std::function<sf::Vector2f(int index, int total, const FormationConfig&)> customPosition;
};

// =========================================================
// MEMBRE DE LA FORMATION (struct publique)
// =========================================================
struct FormationMember {
    Entity* entity = nullptr;
    sf::Vector2f targetPosition;
    sf::Vector2f currentPosition;
    bool moving = false;
    float arrivalTime = 0.f;
    int slotIndex = -1;
};

// =========================================================
// FORMATION
// =========================================================
class Formation {
private:
    std::string m_id;
    FormationType m_type;
    FormationConfig m_config;

    Entity* m_leader = nullptr;
    std::vector<FormationSlot> m_slots;
    std::unordered_map<Entity*, FormationMember> m_members;
    std::vector<Entity*> m_memberList;

    sf::Vector2f m_center;
    float m_rotation = 0.f;
    float m_targetRotation = 0.f;

    bool m_active = true;
    float m_updateTimer = 0.f;

    // Callbacks
    std::function<void(Formation&)> m_onFormationChanged;
    std::function<void(Entity*, const sf::Vector2f&)> m_onMemberMoved;

    void updateSlots();
    void updateMemberPosition(FormationMember& member, float dt);
    sf::Vector2f getWorldPosition(const sf::Vector2f& localOffset) const;
    void assignRoles();
    void sortMembersByPriority();

public:
    Formation(const std::string& id, Entity* leader, const FormationConfig& config = {});
    ~Formation();

    // Gestion des membres
    bool addMember(Entity* entity, FormationRole role = FormationRole::Damage);
    bool removeMember(Entity* entity);
    bool hasMember(Entity* entity) const;
    void clearMembers();
    size_t getMemberCount() const { return m_members.size(); }

    // Accès aux membres
    const std::unordered_map<Entity*, FormationMember>& getMembersMap() const { return m_members; }
    const std::vector<Entity*>& getMembers() const { return m_memberList; }  // UNE SEULE VERSION

    // Configuration
    void setConfig(const FormationConfig& config);
    const FormationConfig& getConfig() const { return m_config; }
    void setType(FormationType type);
    void setSpacing(float spacing);
    void setRotation(float rotation);
    void setActive(bool active);

    // Getters
    const std::string& getId() const { return m_id; }
    Entity* getLeader() const { return m_leader; }
    sf::Vector2f getCenter() const { return m_center; }
    float getRotation() const { return m_rotation; }
    bool isActive() const { return m_active; }

    // Callbacks
    void setOnFormationChanged(std::function<void(Formation&)> cb) { m_onFormationChanged = cb; }
    void setOnMemberMoved(std::function<void(Entity*, const sf::Vector2f&)> cb) { m_onMemberMoved = cb; }

    // Update
    void update(float dt);
    void updateFormation();
    void moveTo(const sf::Vector2f& target, float speed = -1.f);
    void rotateTo(float angle, float speed = -1.f);
};

// =========================================================
// FORMATION MANAGER
// =========================================================
class FormationManager {
private:
    std::unordered_map<std::string, std::unique_ptr<Formation>> m_formations;
    std::unordered_map<Entity*, std::string> m_entityToFormation;

    // Intégrations
    EntityManager* m_entityManager = nullptr;
    Pathfinder* m_pathfinder = nullptr;
    TimerManager* m_timer = nullptr;
    EventBus* m_eventBus = nullptr;

    // Configuration globale
    float m_globalUpdateRate = 0.1f;
    float m_globalTimer = 0.f;
    bool m_autoFormation = false;
    float m_autoFormationRadius = 300.f;

    // Callbacks
    std::function<void(Formation&)> m_onFormationCreated;
    std::function<void(Formation&)> m_onFormationDestroyed;
    std::function<void(Entity*, Formation&)> m_onMemberJoined;
    std::function<void(Entity*, Formation&)> m_onMemberLeft;

    // Formations prédéfinies
    FormationConfig m_presets[6];

    void initPresets();
    void updateAutoFormation(float dt);
    void onEntityMoved(Entity* entity);

public:
    FormationManager();
    ~FormationManager();

    // =========================================================
    // INITIALISATION
    // =========================================================
    void setEntityManager(EntityManager& manager);
    void setPathfinder(Pathfinder& pathfinder);
    void setTimerManager(TimerManager& timer);
    void setEventBus(EventBus& bus);

    // =========================================================
    // GESTION DES FORMATIONS
    // =========================================================
    Formation* createFormation(const std::string& id, Entity* leader, const FormationConfig& config = {});
    void destroyFormation(const std::string& id);
    void destroyFormation(Formation* formation);
    Formation* getFormation(const std::string& id);
    Formation* getFormationByEntity(Entity* entity);
    bool hasFormation(const std::string& id) const;
    void clear();

    // =========================================================
    // GESTION DES MEMBRES
    // =========================================================
    bool addToFormation(const std::string& formationId, Entity* entity, FormationRole role = FormationRole::Damage);
    bool addToFormation(Formation* formation, Entity* entity, FormationRole role = FormationRole::Damage);
    bool removeFromFormation(Entity* entity);
    bool isInFormation(Entity* entity) const;
    Formation* getFormationOf(Entity* entity);

    // =========================================================
    // FORMATIONS RAPIDES
    // =========================================================
    Formation* createLine(const std::string& id, Entity* leader, float spacing = 50.f);
    Formation* createColumn(const std::string& id, Entity* leader, float spacing = 50.f);
    Formation* createSquare(const std::string& id, Entity* leader, float spacing = 50.f);
    Formation* createCircle(const std::string& id, Entity* leader, float radius = 100.f);
    Formation* createWedge(const std::string& id, Entity* leader, float spacing = 50.f, float angle = 45.f);
    Formation* createShieldWall(const std::string& id, Entity* leader, float spacing = 40.f);

    // =========================================================
    // COMMANDES DE MOUVEMENT
    // =========================================================
    void moveFormation(const std::string& id, const sf::Vector2f& target, float speed = -1.f);
    void moveFormation(Formation* formation, const sf::Vector2f& target, float speed = -1.f);
    void rotateFormation(const std::string& id, float angle, float speed = -1.f);
    void stopFormation(const std::string& id);
    void stopAll();

    // =========================================================
    // CONFIGURATION GLOBALE
    // =========================================================
    void setAutoFormation(bool enable, float radius = 300.f);
    void setGlobalUpdateRate(float rate);

    // =========================================================
    // PRESETS
    // =========================================================
    FormationConfig getPreset(FormationType type) const;
    void setPreset(FormationType type, const FormationConfig& config);

    // =========================================================
    // UPDATE & RENDER
    // =========================================================
    void update(float dt);
    void renderDebug(sf::RenderWindow& window);

    // =========================================================
    // CALLBACKS
    // =========================================================
    void setOnFormationCreated(std::function<void(Formation&)> cb) { m_onFormationCreated = cb; }
    void setOnFormationDestroyed(std::function<void(Formation&)> cb) { m_onFormationDestroyed = cb; }
    void setOnMemberJoined(std::function<void(Entity*, Formation&)> cb) { m_onMemberJoined = cb; }
    void setOnMemberLeft(std::function<void(Entity*, Formation&)> cb) { m_onMemberLeft = cb; }

    // =========================================================
    // STATISTIQUES
    // =========================================================
    size_t getFormationCount() const { return m_formations.size(); }
    size_t getTotalMembers() const;
    void printStats() const;
};

} // namespace AI
} // namespace win
