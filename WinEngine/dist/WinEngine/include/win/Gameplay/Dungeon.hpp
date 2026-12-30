#pragma once
#include "win/Graphics/MapLoader.hpp"
// ============================================================================
// Dungeon : generation procedurale de niveaux sur grille (roguelike, RPG, shooter...)
//   - generate()      : salles + couloirs (arbre couvrant + boucles), types de salles,
//                       depart/sortie, porte verrouillee + cle (toujours soluble)
//   - generateCave()  : grottes (automate cellulaire), une seule region connexe
//   - populate()      : placements (ennemis, coffres, cle, boutique) selon la distance au depart
// Sortie = donnees pures (grille + listes) : a toi de creer les entites / de charger les tuiles.
// Deterministe : meme graine => meme niveau.
// ============================================================================
#include <SFML/System/Vector2.hpp>
#include <SFML/Graphics/Rect.hpp>
#include <memory>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <cstdint>

namespace sf { class RenderWindow; }
namespace win {
namespace Physics { class CollisionSystem; class WorldPhysics; }
class Pathfinder;
}

namespace win::Dungeon {

enum class Tile : std::uint8_t { Wall = 0, Floor = 1, Corridor = 2, Door = 3, LockedDoor = 4 };

enum class RoomType { Normal, Start, Exit, Boss, Treasure, Shop, Rest, Key };

struct IntRect { int x = 0, y = 0, w = 0, h = 0; };

struct Room {
    int id = 0;
    IntRect rect;
    RoomType type = RoomType::Normal;
    std::vector<int> neighbors;            // salles reliees par un couloir
    int distance = 0;                      // nombre de salles depuis le depart
    sf::Vector2i center() const { return {rect.x + rect.w / 2, rect.y + rect.h / 2}; }
};

struct Params {
    unsigned seed = 1;
    int width = 60, height = 40;
    int minRooms = 6, maxRooms = 10;
    int minRoomSize = 4, maxRoomSize = 9;
    float loopChance = 0.15f;              // part de liaisons supplementaires (boucles)
    bool bossAtExit = false;
    bool lockedExit = false;               // sortie derriere une porte verrouillee + cle dans une salle accessible
    int treasureRooms = 1;
    bool shopRoom = false;
    bool restRoom = false;
};

struct Placement {
    std::string kind;                      // "enemy", "chest", "key", "shop", "boss"
    sf::Vector2i tile;
    int roomId = -1;
    int level = 1;                         // difficulte (augmente avec la distance au depart)
};

struct PopulateParams {
    unsigned seed = 1;
    float enemiesPerRoomArea = 0.04f;      // ennemis par case de salle
    int maxEnemiesPerRoom = 6;
    int chestsPerTreasureRoom = 2;
};

class Level {
private:
    int m_w = 0, m_h = 0;
    std::vector<Tile> m_tiles;
    std::vector<Room> m_rooms;
    int m_start = -1, m_exit = -1, m_key = -1;

    friend class Generator;

public:
    int width() const { return m_w; }
    int height() const { return m_h; }
    bool inBounds(int x, int y) const { return x >= 0 && y >= 0 && x < m_w && y < m_h; }
    Tile at(int x, int y) const { return inBounds(x, y) ? m_tiles[(size_t)y * m_w + x] : Tile::Wall; }
    void set(int x, int y, Tile t) { if (inBounds(x, y)) m_tiles[(size_t)y * m_w + x] = t; }
    bool isWalkable(int x, int y, bool doorsOpen = false) const;

    const std::vector<Room>& rooms() const { return m_rooms; }
    const Room* startRoom() const { return m_start >= 0 ? &m_rooms[m_start] : nullptr; }
    const Room* exitRoom() const { return m_exit >= 0 ? &m_rooms[m_exit] : nullptr; }
    const Room* keyRoom() const { return m_key >= 0 ? &m_rooms[m_key] : nullptr; }
    sf::Vector2i startTile() const { return m_start >= 0 ? m_rooms[m_start].center() : sf::Vector2i{0, 0}; }
    sf::Vector2i exitTile() const { return m_exit >= 0 ? m_rooms[m_exit].center() : sf::Vector2i{0, 0}; }
    bool hasLock() const;

    void unlockAll();                                           // la cle a ete ramassee
    bool unlock(int x, int y);

    // Cases accessibles depuis (x,y) (4 directions). Les portes verrouillees bloquent sauf doorsOpen.
    std::vector<sf::Vector2i> reachable(sf::Vector2i from, bool doorsOpen = false) const;
    int countTiles(Tile t) const;

    sf::Vector2f tileToWorld(int x, int y, float tileSize) const { return {(x + 0.5f) * tileSize, (y + 0.5f) * tileSize}; }
    std::string toAscii() const;                                // # mur . sol , couloir + porte L verrouillee S depart E sortie K cle
};

class Generator {
public:
    static Level generate(const Params& p);
    static Level generateCave(int width, int height, unsigned seed, float fillChance = 0.45f, int iterations = 4);
    static std::vector<Placement> populate(const Level& level, const PopulateParams& pp);
    // Etage n d'une tour/descente : graine derivee, taille et nombre de salles croissants
    static Params floorParams(const Params& base, int floorIndex);
};

// ============================================================================
// Salles Tiled : assemble des cartes .tmx porte contre porte (independant de la grille ci-dessus).
// Dans Tiled : sur un calque d'objets, placer un rectangle sur chaque ouverture
// et lui donner la propriété texte  dir = N, S, E ou W.
//
// 1) readTemplate()   : lit la taille et les connecteurs d'un .tmx
// 2) generateLayout() : placement pur (déterministe, sans chevauchement)
// 3) RoomMaps         : charge un MapLoader par salle, collisions et rendu
//
// Réglages Tiled facultatifs (s'ils sont absents, les valeurs données en C++ restent) :
//  - propriétés de la carte : weight, maxCount, tags, allow, forbid, rotations/rotate, scale.
//  - propriétés d'une porte : tag, accepts, plus le nom, le type et les propriétés arbitraires.
//  - les autres objets peuvent être distribués par Type/Classe via RoomMaps::onObjectType().
// ============================================================================
enum class Dir { N, E, S, W };

struct Connector {
    Dir dir = Dir::N;
    sf::FloatRect rect;               // rectangle de la porte, local à la carte (pixels)
    sf::Vector2f anchor;              // point de raccord, ramené sur le bord de la carte
    std::string name;
    std::string type;
    std::vector<std::string> tags;
    std::vector<std::string> accepts;
    std::unordered_map<std::string, std::string> properties;

    float width() const { return (dir == Dir::N || dir == Dir::S) ? rect.size.x : rect.size.y; }
};

struct RoomTemplate {
    std::string id;
    std::string mapPath;
    sf::Vector2f size;                // pixels, rempli par readTemplate()
    int weight = 1;                   // chance relative d'être tirée (0 = jamais, sauf départ)
    int maxCount = 0;                 // 0 = illimité
    std::vector<std::string> tags;
    std::vector<Connector> connectors;
    std::vector<int> rotations = {0};
    float scale = 1.f;
    std::vector<std::string> allow;
    std::vector<std::string> forbid;
    std::unordered_map<std::string, std::string> properties;
};

struct PlacedRoom {
    int templateIndex = -1;
    sf::Vector2f position;            // coin haut-gauche dans le monde après rotation et échelle
    sf::Vector2f size;
    int rotation = 0;
    float scale = 1.f;
    int parent = -1;                  // index de la salle d'où elle a été accrochée
    std::vector<int> links;           // par connecteur du modèle : salle voisine, ou -1 (porte libre)
};

struct LayoutParams {
    unsigned seed = 1;
    int roomCount = 8;
    std::string startId;              // vide = premier modèle
    int attempts = 20;                // essais (graines dérivées) pour atteindre roomCount
    float scale = 1.f;
    bool checkDoorWidths = true;
    float doorWidthTolerance = 1.f;
    std::function<bool(const RoomTemplate&, const Connector&,
                       const RoomTemplate&, const Connector&)> canConnect;
};

struct Layout {
    std::vector<PlacedRoom> rooms;
    bool complete = false;            // false : moins de salles que demandé
    std::string error;                // non vide si les modèles sont inutilisables
};

bool readTemplate(RoomTemplate& room, std::string* error = nullptr);
Layout generateLayout(const std::vector<RoomTemplate>& templates, const LayoutParams& params);

Connector placedConnector(const RoomTemplate& room, size_t connector, int rotation, float scale);
sf::Vector2f placedSize(const RoomTemplate& room, int rotation, float scale);

struct DoorInfo {
    size_t room = 0;
    size_t connector = 0;
    int neighbor = -1;
    Connector door;
};

struct RoomObject {
    win::MapObject object;
    size_t room = 0;
    std::string templateId;
};

class RoomMaps {
public:
    RoomMaps();
    ~RoomMaps();
    // À appeler avant build(). Les systèmes doivent survivre à cet objet.
    void setCollisionSystem(win::Physics::CollisionSystem* system) { m_collision = system; }
    void setWorldPhysics(win::Physics::WorldPhysics* physics) { m_physics = physics; }

    // closeOpenDoors : pose un mur sur chaque porte sans voisine (selon le rectangle Tiled).
    bool build(const Layout& layout, const std::vector<RoomTemplate>& templates, bool closeOpenDoors = true);
    void clear();
    void onObjectType(const std::string& type, std::function<void(const RoomObject&)> handler) {
        m_handlers[type].push_back(std::move(handler));
    }
    const std::vector<DoorInfo>& doors() const { return m_doors; }
    bool buildNavMesh(win::Pathfinder& pathfinder, float agentRadius) const;

    void render(sf::RenderWindow& window);
    void renderCollisions(sf::RenderWindow& window);

    size_t size() const { return m_maps.size(); }
    win::MapLoader& map(size_t room) { return *m_maps.at(room); }
    const win::MapLoader& map(size_t room) const { return *m_maps.at(room); }

    // Objets de toutes les salles, avec position/bounds en coordonnées MONDE.
    std::vector<win::MapObject> worldObjectsByType(const std::string& type) const;

private:
    std::vector<std::unique_ptr<win::MapLoader>> m_maps;
    std::vector<std::string> m_templateIds;
    std::vector<DoorInfo> m_doors;
    std::unordered_map<std::string, std::vector<std::function<void(const RoomObject&)>>> m_handlers;
    win::Physics::CollisionSystem* m_collision = nullptr;
    win::Physics::WorldPhysics* m_physics = nullptr;
};

} // namespace win::Dungeon
