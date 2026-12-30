#pragma once
#include <SFML/Graphics.hpp>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>

// Forward declarations pour Recast/Detour
struct dtNavMesh;
struct dtNavMeshQuery;
struct dtQueryFilter;
struct dtCrowd;

namespace win {

// Configuration du pathfinding
struct NavMeshConfig {
    float cellSize = 0.3f;           // Taille d'une cellule (mètres)
    float cellHeight = 0.2f;         // Hauteur d'une cellule
    float agentHeight = 2.0f;        // Hauteur de l'agent
    float agentRadius = 0.6f;        // Rayon de l'agent
    float agentMaxClimb = 0.9f;      // Hauteur de marche max
    float agentMaxSlope = 45.0f;     // Pente max
    float walkableHeight = 2.0f;     // Hauteur walkable
    float walkableRadius = 0.6f;     // Rayon walkable
    float walkableClimb = 0.9f;      // Climbable
    float maxEdgeLen = 12.0f;        // Longueur max d'arête
    float maxSimplificationError = 1.3f; // Erreur de simplification
    int minRegionArea = 8;           // Zone min region
    int mergeRegionArea = 20;        // Zone merge
    int maxVertsPerPoly = 6;         // Max vertices par polygone
    float detailSampleDist = 6.0f;   // Distance échantillonnage détail
    float detailSampleMaxError = 1.0f; // Erreur max détail
};

// Résultat du pathfinding
struct PathResult {
    std::vector<sf::Vector2f> points;
    std::vector<sf::Vector3f> points3D;
    float totalDistance = 0.f;
    float totalCost = 0.f;
    bool success = false;
    std::string error;
};

// Type de filtre pour le pathfinding
enum class FilterType {
    Default,     // Filtre par défaut
    Walkable,    // Uniquement walkable
    AvoidEnemies,// Évite les ennemis
    PreferGround // Préfère le sol
};

class Pathfinder {
private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    sf::Vector2f m_offset;
    bool m_initialized;

public:
    Pathfinder();
    ~Pathfinder();

    // =========================================================
    // INITIALISATION
    // =========================================================
    bool init(const NavMeshConfig& config = NavMeshConfig());
    void setOffset(const sf::Vector2f& offset);
    void setFilter(FilterType type);

    // =========================================================
    // CONSTRUCTION DU NAVMESH
    // =========================================================
    bool buildFromGeometry(const std::vector<sf::Vector3f>& vertices,
                           const std::vector<int>& triangles);

    bool buildFromMap(const class MapLoader& map);
    bool buildFromMaps(const std::vector<const class MapLoader*>& maps);

    // =========================================================
    // PATHFINDING
    // =========================================================
    PathResult findPath(const sf::Vector2f& start, const sf::Vector2f& end);
    PathResult findPath3D(const sf::Vector3f& start, const sf::Vector3f& end);

    // =========================================================
    // RAYCAST
    // =========================================================
    struct RaycastHit {
        sf::Vector3f position;
        sf::Vector3f normal;
        float distance = 0.f;
        bool hit = false;
        int hitEdgeIndex = -1;
    };

    RaycastHit raycast(const sf::Vector2f& start, const sf::Vector2f& end);
    RaycastHit raycast3D(const sf::Vector3f& start, const sf::Vector3f& end);

    // =========================================================
    // UTILITAIRES
    // =========================================================
    sf::Vector2f findNearestPoint(const sf::Vector2f& point);
    sf::Vector3f findNearestPoint3D(const sf::Vector3f& point);
    bool isWalkable(const sf::Vector2f& point);
    float getHeightAt(const sf::Vector2f& point);

    // =========================================================
    // OBSTACLES DYNAMIQUES
    // =========================================================
    struct DynamicObstacle {
        std::string name;
        sf::FloatRect bounds;
        float radius = 0.f;
        bool active = true;
    };

    void addObstacle(const DynamicObstacle& obstacle);
    void removeObstacle(const std::string& name);
    void clearObstacles();
    void updateObstacles(float dt);

    // =========================================================
    // DEBUG
    // =========================================================
    void renderDebug(sf::RenderWindow& window);
    void setDebugEnabled(bool enabled);
    void setDebugColor(const sf::Color& color);

    bool isValid() const { return m_initialized; }
    float getAgentRadius() const;
    float getAgentHeight() const;
};

} // namespace win
