#include "win/Graphics/MapLoader.hpp"
#include <SFML/Graphics.hpp>
#include <memory>
#include <tmxlite/Map.hpp>
#include <tmxlite/ObjectGroup.hpp>
#include "win/Gameplay/Dungeon.hpp"
#include "win/AI/Pathfinder.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <queue>
#include <random>
#include <stdexcept>

namespace win::Dungeon {

namespace {

struct Rng {
    std::mt19937 g;
    explicit Rng(unsigned s) : g(s) {}
    int range(int a, int b) { return b <= a ? a : a + (int)(g() % (unsigned)(b - a + 1)); }   // portable : pas de uniform_int_distribution
    float unit() { return (g() & 0xFFFFFF) / 16777216.f; }
};

bool overlaps(const IntRect& a, const IntRect& b, int pad) {
    return a.x - pad < b.x + b.w && a.x + a.w + pad > b.x && a.y - pad < b.y + b.h && a.y + a.h + pad > b.y;
}

} // namespace

// ============================================================================
// Level
// ============================================================================
bool Level::isWalkable(int x, int y, bool doorsOpen) const {
    Tile t = at(x, y);
    if (t == Tile::Wall) return false;
    if (t == Tile::LockedDoor) return doorsOpen;
    return true;
}

bool Level::hasLock() const { return countTiles(Tile::LockedDoor) > 0; }

int Level::countTiles(Tile t) const {
    return (int)std::count(m_tiles.begin(), m_tiles.end(), t);
}

void Level::unlockAll() {
    for (auto& t : m_tiles) if (t == Tile::LockedDoor) t = Tile::Door;
}

bool Level::unlock(int x, int y) {
    if (at(x, y) != Tile::LockedDoor) return false;
    set(x, y, Tile::Door);
    return true;
}

std::vector<sf::Vector2i> Level::reachable(sf::Vector2i from, bool doorsOpen) const {
    std::vector<sf::Vector2i> out;
    if (!isWalkable(from.x, from.y, doorsOpen)) return out;
    std::vector<char> seen((size_t)m_w * m_h, 0);
    std::queue<sf::Vector2i> q;
    q.push(from); seen[(size_t)from.y * m_w + from.x] = 1;
    static const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
    while (!q.empty()) {
        sf::Vector2i c = q.front(); q.pop();
        out.push_back(c);
        for (int d = 0; d < 4; ++d) {
            int nx = c.x + dx[d], ny = c.y + dy[d];
            if (!isWalkable(nx, ny, doorsOpen) || seen[(size_t)ny * m_w + nx]) continue;
            seen[(size_t)ny * m_w + nx] = 1;
            q.push({nx, ny});
        }
    }
    return out;
}

std::string Level::toAscii() const {
    std::string s;
    for (int y = 0; y < m_h; ++y) {
        for (int x = 0; x < m_w; ++x) {
            char c = '#';
            switch (at(x, y)) {
                case Tile::Floor: c = '.'; break;
                case Tile::Corridor: c = ','; break;
                case Tile::Door: c = '+'; break;
                case Tile::LockedDoor: c = 'L'; break;
                default: break;
            }
            s += c;
        }
        s += '\n';
    }
    auto mark = [&](int room, char ch) {
        if (room < 0) return;
        sf::Vector2i c = m_rooms[room].center();
        if (inBounds(c.x, c.y)) s[(size_t)c.y * (m_w + 1) + c.x] = ch;
    };
    mark(m_start, 'S'); mark(m_exit, 'E'); mark(m_key, 'K');
    return s;
}

// ============================================================================
// Generator
// ============================================================================
Level Generator::generate(const Params& p) {
    Level lv;
    lv.m_w = std::max(16, p.width);
    lv.m_h = std::max(16, p.height);
    lv.m_tiles.assign((size_t)lv.m_w * lv.m_h, Tile::Wall);
    Rng rng(p.seed);

    // ---- 1. salles (placement aleatoire avec rejet, marge de 2 cases) ----
    int target = rng.range(std::max(2, p.minRooms), std::max(std::max(2, p.minRooms), p.maxRooms));
    int minS = std::max(3, p.minRoomSize), maxS = std::max(minS, p.maxRoomSize);
    for (int attempt = 0; attempt < target * 60 && (int)lv.m_rooms.size() < target; ++attempt) {
        IntRect r;
        r.w = rng.range(minS, maxS); r.h = rng.range(minS, maxS);
        if (r.w > lv.m_w - 4 || r.h > lv.m_h - 4) continue;
        r.x = rng.range(2, lv.m_w - r.w - 2);
        r.y = rng.range(2, lv.m_h - r.h - 2);
        bool ok = true;
        for (const auto& o : lv.m_rooms) if (overlaps(r, o.rect, 2)) { ok = false; break; }
        if (!ok) continue;
        Room room; room.id = (int)lv.m_rooms.size(); room.rect = r;
        lv.m_rooms.push_back(room);
    }
    if (lv.m_rooms.size() < 2) {                      // carte trop petite : deux salles de secours
        lv.m_rooms.clear();
        Room a; a.id = 0; a.rect = {2, 2, 4, 4};
        Room b; b.id = 1; b.rect = {lv.m_w - 7, lv.m_h - 7, 4, 4};
        lv.m_rooms = {a, b};
    }
    for (const auto& r : lv.m_rooms)
        for (int y = r.rect.y; y < r.rect.y + r.rect.h; ++y)
            for (int x = r.rect.x; x < r.rect.x + r.rect.w; ++x) lv.set(x, y, Tile::Floor);

    // ---- 2. liaisons : arbre couvrant minimal (Prim) + boucles ----
    int n = (int)lv.m_rooms.size();
    auto dist = [&](int a, int b) {
        auto ca = lv.m_rooms[a].center(), cb = lv.m_rooms[b].center();
        return std::abs(ca.x - cb.x) + std::abs(ca.y - cb.y);
    };
    std::vector<std::pair<int, int>> edges;
    std::vector<char> inTree(n, 0);
    inTree[0] = 1;
    for (int k = 1; k < n; ++k) {
        int ba = -1, bb = -1, bd = 1 << 30;
        for (int a = 0; a < n; ++a) if (inTree[a])
            for (int b = 0; b < n; ++b) if (!inTree[b] && dist(a, b) < bd) { bd = dist(a, b); ba = a; bb = b; }
        inTree[bb] = 1;
        edges.push_back({ba, bb});
    }
    auto linked = [&](int a, int b) {
        for (auto& e : edges) if ((e.first == a && e.second == b) || (e.first == b && e.second == a)) return true;
        return false;
    };
    for (int a = 0; a < n; ++a)
        for (int b = a + 1; b < n; ++b)
            if (!linked(a, b) && rng.unit() < p.loopChance && dist(a, b) < (lv.m_w + lv.m_h) / 2)
                edges.push_back({a, b});

    // ---- 3. couloirs en L, centre a centre ----
    for (auto& e : edges) {
        lv.m_rooms[e.first].neighbors.push_back(e.second);
        lv.m_rooms[e.second].neighbors.push_back(e.first);
        auto a = lv.m_rooms[e.first].center(), b = lv.m_rooms[e.second].center();
        bool horizFirst = rng.range(0, 1) == 0;
        auto carve = [&](int x, int y) { if (lv.at(x, y) == Tile::Wall) lv.set(x, y, Tile::Corridor); };
        if (horizFirst) {
            for (int x = std::min(a.x, b.x); x <= std::max(a.x, b.x); ++x) carve(x, a.y);
            for (int y = std::min(a.y, b.y); y <= std::max(a.y, b.y); ++y) carve(b.x, y);
        } else {
            for (int y = std::min(a.y, b.y); y <= std::max(a.y, b.y); ++y) carve(a.x, y);
            for (int x = std::min(a.x, b.x); x <= std::max(a.x, b.x); ++x) carve(x, b.y);
        }
    }

    // ---- 4. depart, distances, sortie la plus eloignee ----
    lv.m_start = 0;
    std::vector<int> d(n, -1);
    std::queue<int> q; q.push(0); d[0] = 0;
    while (!q.empty()) {
        int c = q.front(); q.pop();
        for (int nb : lv.m_rooms[c].neighbors) if (d[nb] < 0) { d[nb] = d[c] + 1; q.push(nb); }
    }
    for (int i = 0; i < n; ++i) lv.m_rooms[i].distance = std::max(0, d[i]);
    int far = 1;
    for (int i = 1; i < n; ++i) if (d[i] > d[far] || (d[i] == d[far] && dist(0, i) > dist(0, far))) far = i;
    lv.m_exit = far;
    lv.m_rooms[lv.m_start].type = RoomType::Start;
    lv.m_rooms[lv.m_exit].type = p.bossAtExit ? RoomType::Boss : RoomType::Exit;

    // ---- 5. types des autres salles ----
    std::vector<int> free;
    for (int i = 0; i < n; ++i) if (i != lv.m_start && i != lv.m_exit) free.push_back(i);
    for (size_t i = free.size(); i > 1; --i) std::swap(free[i - 1], free[rng.g() % i]);   // melange deterministe
    auto take = [&](RoomType t) { if (free.empty()) return; lv.m_rooms[free.back()].type = t; free.pop_back(); };
    for (int i = 0; i < p.treasureRooms; ++i) take(RoomType::Treasure);
    if (p.shopRoom) take(RoomType::Shop);
    if (p.restRoom) take(RoomType::Rest);

    // ---- 6. porte verrouillee devant la sortie + cle atteignable sans la franchir ----
    if (p.lockedExit) {
        const IntRect& ex = lv.m_rooms[lv.m_exit].rect;
        std::vector<std::pair<int, int>> doors;
        for (int y = ex.y - 1; y <= ex.y + ex.h; ++y)
            for (int x = ex.x - 1; x <= ex.x + ex.w; ++x) {
                bool inside = x >= ex.x && x < ex.x + ex.w && y >= ex.y && y < ex.y + ex.h;
                if (inside || lv.at(x, y) != Tile::Corridor) continue;
                // case de couloir collee a la salle (hors coins) : devient une porte
                bool adj = (x >= ex.x && x < ex.x + ex.w && (y == ex.y - 1 || y == ex.y + ex.h)) ||
                           (y >= ex.y && y < ex.y + ex.h && (x == ex.x - 1 || x == ex.x + ex.w));
                if (adj) doors.push_back({x, y});
            }
        for (auto& dd : doors) lv.set(dd.first, dd.second, Tile::LockedDoor);
        if (!doors.empty()) {
            auto region = lv.reachable(lv.startTile(), false);
            std::vector<int> candidates;
            for (int i = 0; i < n; ++i) {
                if (i == lv.m_start || i == lv.m_exit) continue;
                auto c = lv.m_rooms[i].center();
                bool ok = std::any_of(region.begin(), region.end(), [&](const sf::Vector2i& v) { return v == c; });
                if (ok) candidates.push_back(i);
            }
            if (candidates.empty()) {
                // aucune autre salle accessible : on renonce au verrou (niveau toujours soluble)
                lv.unlockAll();
            } else {
                lv.m_key = candidates[rng.g() % candidates.size()];
                if (lv.m_rooms[lv.m_key].type == RoomType::Normal) lv.m_rooms[lv.m_key].type = RoomType::Key;
            }
        }
    }
    return lv;
}

Level Generator::generateCave(int width, int height, unsigned seed, float fillChance, int iterations) {
    Level lv;
    lv.m_w = std::max(8, width); lv.m_h = std::max(8, height);
    lv.m_tiles.assign((size_t)lv.m_w * lv.m_h, Tile::Wall);
    Rng rng(seed);
    for (int y = 1; y < lv.m_h - 1; ++y)
        for (int x = 1; x < lv.m_w - 1; ++x)
            if (rng.unit() >= fillChance) lv.set(x, y, Tile::Floor);
    for (int it = 0; it < iterations; ++it) {
        Level next = lv;
        for (int y = 1; y < lv.m_h - 1; ++y)
            for (int x = 1; x < lv.m_w - 1; ++x) {
                int walls = 0;
                for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx)
                    if (lv.at(x + dx, y + dy) == Tile::Wall) ++walls;
                next.set(x, y, walls >= 5 ? Tile::Wall : Tile::Floor);
            }
        lv = std::move(next);
    }
    // garde la plus grande region connexe
    std::vector<int> label((size_t)lv.m_w * lv.m_h, -1);
    std::vector<std::vector<sf::Vector2i>> regions;
    for (int y = 0; y < lv.m_h; ++y)
        for (int x = 0; x < lv.m_w; ++x) {
            if (lv.at(x, y) == Tile::Wall || label[(size_t)y * lv.m_w + x] >= 0) continue;
            auto cells = lv.reachable({x, y});
            for (auto& c : cells) label[(size_t)c.y * lv.m_w + c.x] = (int)regions.size();
            regions.push_back(std::move(cells));
        }
    if (regions.empty()) {                      // tout est mur : on ouvre un petit carre central
        for (int y = lv.m_h / 2 - 1; y <= lv.m_h / 2 + 1; ++y)
            for (int x = lv.m_w / 2 - 1; x <= lv.m_w / 2 + 1; ++x) lv.set(x, y, Tile::Floor);
        regions.push_back(lv.reachable({lv.m_w / 2, lv.m_h / 2}));
    }
    size_t best = 0;
    for (size_t i = 1; i < regions.size(); ++i) if (regions[i].size() > regions[best].size()) best = i;
    std::fill(lv.m_tiles.begin(), lv.m_tiles.end(), Tile::Wall);
    for (auto& c : regions[best]) lv.set(c.x, c.y, Tile::Floor);

    // depart = premiere case, sortie = case la plus eloignee (BFS)
    sf::Vector2i s = regions[best].front();
    sf::Vector2i e = s;
    {   // le BFS de reachable() renvoie les cases par distance croissante : la derniere est la plus lointaine
        auto order = lv.reachable(s);
        e = order.back();
    }
    Room rs; rs.id = 0; rs.rect = {s.x, s.y, 1, 1}; rs.type = RoomType::Start;
    Room re; re.id = 1; re.rect = {e.x, e.y, 1, 1}; re.type = RoomType::Exit;
    re.distance = 1; rs.neighbors = {1}; re.neighbors = {0};
    lv.m_rooms = {rs, re};
    lv.m_start = 0; lv.m_exit = 1;
    return lv;
}

std::vector<Placement> Generator::populate(const Level& level, const PopulateParams& pp) {
    std::vector<Placement> out;
    Rng rng(pp.seed);
    auto randomTile = [&](const Room& r) {
        return sf::Vector2i{rng.range(r.rect.x, r.rect.x + r.rect.w - 1), rng.range(r.rect.y, r.rect.y + r.rect.h - 1)};
    };
    for (const auto& r : level.rooms()) {
        int level_ = 1 + r.distance;
        int area = r.rect.w * r.rect.h;
        switch (r.type) {
            case RoomType::Start: case RoomType::Rest: break;
            case RoomType::Shop: out.push_back({"shop", r.center(), r.id, level_}); break;
            case RoomType::Treasure:
                for (int i = 0; i < pp.chestsPerTreasureRoom; ++i) out.push_back({"chest", randomTile(r), r.id, level_});
                break;
            case RoomType::Boss: out.push_back({"boss", r.center(), r.id, level_ + 1}); break;
            default: {
                int n = std::min(pp.maxEnemiesPerRoom, (int)std::lround(area * pp.enemiesPerRoomArea));
                if (r.type == RoomType::Exit) n = std::min(n, 1);
                for (int i = 0; i < n; ++i) out.push_back({"enemy", randomTile(r), r.id, level_});
            }
        }
    }
    if (const Room* k = level.keyRoom()) out.push_back({"key", k->center(), k->id, 1});
    return out;
}

Params Generator::floorParams(const Params& base, int floorIndex) {
    Params p = base;
    p.seed = base.seed * 2654435761u + (unsigned)floorIndex * 40503u + 17u;
    p.width = std::min(base.width + floorIndex * 4, 160);
    p.height = std::min(base.height + floorIndex * 3, 120);
    p.minRooms = base.minRooms + floorIndex / 2;
    p.maxRooms = base.maxRooms + floorIndex;
    return p;
}

// ============================================================================
// Salles Tiled
// ============================================================================
namespace {

constexpr float kEps = 0.5f;

Dir opposite(Dir d) { return static_cast<Dir>((static_cast<int>(d) + 2) % 4); }

bool parseDir(const std::string& s, Dir& out) {
    if (s == "N" || s == "n") out = Dir::N;
    else if (s == "E" || s == "e") out = Dir::E;
    else if (s == "S" || s == "s") out = Dir::S;
    else if (s == "W" || s == "w") out = Dir::W;
    else return false;
    return true;
}

bool overlaps(sf::Vector2f ap, sf::Vector2f as, sf::Vector2f bp, sf::Vector2f bs) {
    return ap.x < bp.x + bs.x - kEps && bp.x < ap.x + as.x - kEps &&
           ap.y < bp.y + bs.y - kEps && bp.y < ap.y + as.y - kEps;
}

struct Candidate { int templateIndex, connector, room, roomConnector, rotation; sf::Vector2f position; };

struct Variant {
    int rotation = 0;
    float scale = 1.f;
    sf::Vector2f size;
    std::vector<Connector> connectors;
};

int normalizeRotation(int rotation) { return ((rotation % 360) + 360) % 360; }

std::vector<std::string> splitList(const std::string& value) {
    std::vector<std::string> result;
    std::string current;
    const auto flush = [&] {
        const auto first = current.find_first_not_of(" \t");
        if (first != std::string::npos) {
            const auto last = current.find_last_not_of(" \t");
            result.push_back(current.substr(first, last - first + 1));
        }
        current.clear();
    };
    for (const char ch : value) {
        if (ch == ',' || ch == ';') flush();
        else current += ch;
    }
    flush();
    return result;
}

bool contains(const std::vector<std::string>& values, const std::string& value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

bool intersects(const std::vector<std::string>& first, const std::vector<std::string>& second) {
    return std::any_of(first.begin(), first.end(),
                       [&](const std::string& value) { return contains(second, value); });
}

bool compatible(const RoomTemplate& a, const Connector& doorA,
                const RoomTemplate& b, const Connector& doorB, const LayoutParams& params) {
    if (doorB.dir != opposite(doorA.dir)) return false;
    if (params.checkDoorWidths && doorA.width() > 0.f && doorB.width() > 0.f &&
        std::abs(doorA.width() - doorB.width()) > params.doorWidthTolerance) return false;
    if (!doorA.accepts.empty() && !intersects(doorA.accepts, doorB.tags)) return false;
    if (!doorB.accepts.empty() && !intersects(doorB.accepts, doorA.tags)) return false;
    if (!a.allow.empty() && !intersects(a.allow, b.tags)) return false;
    if (!b.allow.empty() && !intersects(b.allow, a.tags)) return false;
    if (intersects(a.forbid, b.tags) || intersects(b.forbid, a.tags)) return false;
    return !params.canConnect || params.canConnect(a, doorA, b, doorB);
}

// Relie aussi les portes qui se retrouvent face à face sans avoir servi à l'accroche (boucles).
void linkTouchingDoors(std::vector<PlacedRoom>& rooms, const std::vector<RoomTemplate>& templates,
                       const LayoutParams& params) {
    for (size_t a = 0; a < rooms.size(); ++a)
        for (size_t b = a + 1; b < rooms.size(); ++b) {
            const RoomTemplate& ta = templates[rooms[a].templateIndex];
            const RoomTemplate& tb = templates[rooms[b].templateIndex];
            for (size_t i = 0; i < ta.connectors.size(); ++i)
                for (size_t j = 0; j < tb.connectors.size(); ++j) {
                    if (rooms[a].links[i] >= 0 || rooms[b].links[j] >= 0) continue;
                    const Connector ca = placedConnector(ta, i, rooms[a].rotation, rooms[a].scale);
                    const Connector cb = placedConnector(tb, j, rooms[b].rotation, rooms[b].scale);
                    const sf::Vector2f d = (rooms[a].position + ca.anchor) -
                                            (rooms[b].position + cb.anchor);
                    if (std::abs(d.x) > kEps || std::abs(d.y) > kEps) continue;
                    if (!compatible(ta, ca, tb, cb, params)) continue;
                    rooms[a].links[i] = static_cast<int>(b);
                    rooms[b].links[j] = static_cast<int>(a);
                }
        }
}

} // namespace

sf::Vector2f placedSize(const RoomTemplate& room, int rotation, float scale) {
    const int normalized = normalizeRotation(rotation);
    const sf::Vector2f unscaled = (normalized == 90 || normalized == 270)
                                      ? sf::Vector2f(room.size.y, room.size.x)
                                      : room.size;
    return unscaled * scale;
}

Connector placedConnector(const RoomTemplate& room, size_t connector, int rotation, float scale) {
    Connector placed = room.connectors.at(connector);
    const int normalized = normalizeRotation(rotation);
    const sf::Vector2f size = room.size;
    const auto turn = [&](const sf::Vector2f& point) {
        if (normalized == 90) return sf::Vector2f(size.y - point.y, point.x);
        if (normalized == 180) return sf::Vector2f(size.x - point.x, size.y - point.y);
        if (normalized == 270) return sf::Vector2f(point.y, size.x - point.x);
        return point;
    };
    const sf::Vector2f a = turn(placed.rect.position);
    const sf::Vector2f b = turn(placed.rect.position + placed.rect.size);
    placed.rect = sf::FloatRect(
        {std::min(a.x, b.x) * scale, std::min(a.y, b.y) * scale},
        {std::abs(b.x - a.x) * scale, std::abs(b.y - a.y) * scale});
    placed.anchor = turn(placed.anchor) * scale;
    placed.dir = static_cast<Dir>((static_cast<int>(placed.dir) + normalized / 90) % 4);
    return placed;
}

bool readTemplate(RoomTemplate& room, std::string* error) {
    const auto fail = [&](const std::string& why) {
        if (error) *error = room.mapPath + " : " + why;
        return false;
    };
    tmx::Map map;
    if (!map.load(room.mapPath)) return fail("carte illisible");

    room.size = {static_cast<float>(map.getTileCount().x * map.getTileSize().x),
                 static_cast<float>(map.getTileCount().y * map.getTileSize().y)};
    if (room.size.x <= 0.f || room.size.y <= 0.f) return fail("taille nulle");

    for (const auto& property : map.getProperties()) {
        const std::string& key = property.getName();
        const std::string value = win::tmxPropertyToString(property);
        room.properties[key] = value;
        try {
            if (key == "weight") room.weight = std::stoi(value);
            else if (key == "maxCount") room.maxCount = std::stoi(value);
            else if (key == "scale") room.scale = std::stof(value);
            else if (key == "allow") room.allow = splitList(value);
            else if (key == "forbid") room.forbid = splitList(value);
            else if (key == "tags") {
                for (const auto& tag : splitList(value)) {
                    if (!contains(room.tags, tag)) room.tags.push_back(tag);
                }
            } else if (key == "rotate") {
                room.rotations = (value == "true" || value == "1")
                                     ? std::vector<int>{0, 90, 180, 270}
                                     : std::vector<int>{0};
            }
        } catch (const std::exception&) {
            return fail("propriete de carte invalide : " + key + " = " + value);
        }
    }
    if (const auto rotations = room.properties.find("rotations"); rotations != room.properties.end()) {
        room.rotations.clear();
        for (const auto& item : splitList(rotations->second)) {
            try {
                room.rotations.push_back(std::stoi(item));
            } catch (const std::exception&) {
                return fail("rotations invalide : " + rotations->second);
            }
        }
    }
    if (!(room.scale > 0.f)) return fail("scale doit etre positif");
    for (int rotation : room.rotations) {
        if (rotation % 90 != 0) return fail("une rotation doit etre un multiple de 90");
    }

    room.connectors.clear();
    for (const auto& layer : map.getLayers()) {
        if (layer->getType() != tmx::Layer::Type::Object) continue;
        for (const auto& obj : layer->getLayerAs<tmx::ObjectGroup>().getObjects()) {
            for (const auto& prop : obj.getProperties()) {
                if (prop.getName() != "dir") continue;
                Connector c;
                if (prop.getType() != tmx::Property::Type::String || !parseDir(prop.getStringValue(), c.dir))
                    return fail("propriete dir invalide (attendu N, S, E ou W) sur l'objet '" + obj.getName() + "'");
                const auto box = obj.getAABB();
                const sf::Vector2f pos(obj.getPosition().x, obj.getPosition().y);
                c.rect = sf::FloatRect(pos, {box.width, box.height});
                c.name = obj.getName();
                c.type = obj.getType();
                for (const auto& property : obj.getProperties()) {
                    c.properties[property.getName()] = win::tmxPropertyToString(property);
                }
                if (c.properties.count("tag")) c.tags = splitList(c.properties["tag"]);
                if (c.properties.count("accepts")) c.accepts = splitList(c.properties["accepts"]);
                c.anchor = pos + c.rect.size * 0.5f;
                // Raccord exactement sur le bord : le rectangle peut être dessiné à l'intérieur de la carte.
                if (c.dir == Dir::N) c.anchor.y = 0.f;
                if (c.dir == Dir::S) c.anchor.y = room.size.y;
                if (c.dir == Dir::W) c.anchor.x = 0.f;
                if (c.dir == Dir::E) c.anchor.x = room.size.x;
                room.connectors.push_back(c);
            }
        }
    }
    if (room.connectors.empty()) return fail("aucun objet avec la propriete dir");
    return true;
}

Layout generateLayout(const std::vector<RoomTemplate>& templates, const LayoutParams& params) {
    Layout best;
    if (templates.empty()) { best.error = "aucun modele de salle"; return best; }

    int start = 0;
    if (!params.startId.empty()) {
        start = -1;
        for (size_t i = 0; i < templates.size(); ++i)
            if (templates[i].id == params.startId) start = static_cast<int>(i);
        if (start < 0) { best.error = "salle de depart inconnue : " + params.startId; return best; }
    }
    if (!(params.scale > 0.f)) { best.error = "echelle invalide"; return best; }
    for (const auto& t : templates) {
        if (t.size.x <= 0.f || t.size.y <= 0.f) { best.error = "modele non lu (readTemplate) : " + t.id; return best; }
        if (!(t.scale > 0.f)) { best.error = "echelle invalide : " + t.id; return best; }
        for (int rotation : t.rotations) {
            if (rotation % 90 != 0) { best.error = "rotation non multiple de 90 : " + t.id; return best; }
        }
    }
    if (params.roomCount <= 0) { best.complete = true; return best; }

    std::vector<std::vector<Variant>> variants(templates.size());
    unsigned weightUnit = 1;
    for (size_t ti = 0; ti < templates.size(); ++ti) {
        const RoomTemplate& room = templates[ti];
        std::vector<int> rotations;
        for (int rotation : room.rotations) {
            const int normalized = normalizeRotation(rotation);
            if (std::find(rotations.begin(), rotations.end(), normalized) == rotations.end()) {
                rotations.push_back(normalized);
            }
        }
        if (rotations.empty()) rotations.push_back(0);
        for (int rotation : rotations) {
            Variant variant;
            variant.rotation = rotation;
            variant.scale = room.scale * params.scale;
            variant.size = placedSize(room, rotation, variant.scale);
            for (size_t c = 0; c < room.connectors.size(); ++c) {
                variant.connectors.push_back(placedConnector(room, c, rotation, variant.scale));
            }
            variants[ti].push_back(std::move(variant));
        }
        weightUnit = std::lcm(weightUnit, static_cast<unsigned>(rotations.size()));
    }

    const int attempts = std::max(1, params.attempts);
    for (int attempt = 0; attempt < attempts; ++attempt) {
        // mt19937 + modulo : même résultat sur tous les compilateurs.
        std::mt19937 rng(params.seed + static_cast<unsigned>(attempt) * 7919u);
        std::vector<PlacedRoom> rooms;
        std::vector<int> used(templates.size(), 0);

        const auto add = [&](int ti, const Variant& variant, sf::Vector2f pos, int parent) {
            PlacedRoom r;
            r.templateIndex = ti;
            r.position = pos;
            r.size = variant.size;
            r.rotation = variant.rotation;
            r.scale = variant.scale;
            r.parent = parent;
            r.links.assign(templates[ti].connectors.size(), -1);
            rooms.push_back(std::move(r));
            ++used[ti];
        };
        const auto variantOf = [&](int ti, int rotation) -> const Variant& {
            for (const Variant& variant : variants[ti]) {
                if (variant.rotation == rotation) return variant;
            }
            return variants[ti].front();
        };
        add(start, variants[start].front(), {0.f, 0.f}, -1);

        while (static_cast<int>(rooms.size()) < params.roomCount) {
            std::vector<Candidate> candidates;
            std::vector<unsigned> weights;
            unsigned total = 0;
            for (size_t r = 0; r < rooms.size(); ++r) {
                const RoomTemplate& from = templates[rooms[r].templateIndex];
                const Variant& fromVariant = variantOf(rooms[r].templateIndex, rooms[r].rotation);
                for (size_t c = 0; c < from.connectors.size(); ++c) {
                    if (rooms[r].links[c] >= 0) continue;
                    const Connector& door = fromVariant.connectors[c];
                    for (size_t ti = 0; ti < templates.size(); ++ti) {
                        const auto& t = templates[ti];
                        if (t.weight <= 0 || (t.maxCount > 0 && used[ti] >= t.maxCount)) continue;
                        for (const Variant& variant : variants[ti]) {
                            for (size_t k = 0; k < variant.connectors.size(); ++k) {
                                if (!compatible(from, door, t, variant.connectors[k], params)) continue;
                                const sf::Vector2f position =
                                    rooms[r].position + door.anchor - variant.connectors[k].anchor;
                                const bool blocked = std::any_of(
                                    rooms.begin(), rooms.end(), [&](const PlacedRoom& other) {
                                        return overlaps(position, variant.size, other.position, other.size);
                                    });
                                if (blocked) continue;
                                candidates.push_back({static_cast<int>(ti), static_cast<int>(k),
                                                      static_cast<int>(r), static_cast<int>(c),
                                                      variant.rotation, position});
                                total += static_cast<unsigned>(t.weight) *
                                         (weightUnit / static_cast<unsigned>(variants[ti].size()));
                                weights.push_back(total);
                            }
                        }
                    }
                }
            }
            if (candidates.empty()) break;   // cul-de-sac : on réessaie avec une autre graine

            const unsigned roll = static_cast<unsigned>(rng()) % total;
            const size_t pick = std::upper_bound(weights.begin(), weights.end(), roll) - weights.begin();
            const Candidate& chosen = candidates[pick];
            const int index = static_cast<int>(rooms.size());
            add(chosen.templateIndex, variantOf(chosen.templateIndex, chosen.rotation),
                chosen.position, chosen.room);
            rooms[chosen.room].links[chosen.roomConnector] = index;
            rooms[index].links[chosen.connector] = chosen.room;
        }

        if (rooms.size() > best.rooms.size()) best.rooms = std::move(rooms);
        if (static_cast<int>(best.rooms.size()) >= params.roomCount) { best.complete = true; break; }
    }
    linkTouchingDoors(best.rooms, templates, params);
    return best;
}

RoomMaps::RoomMaps() = default;
RoomMaps::~RoomMaps() = default;
void RoomMaps::clear() {
    m_maps.clear();
    m_templateIds.clear();
    m_doors.clear();
}

bool RoomMaps::build(const Layout& layout, const std::vector<RoomTemplate>& templates, bool closeOpenDoors) {
    clear();
    for (size_t i = 0; i < layout.rooms.size(); ++i) {
        const PlacedRoom& room = layout.rooms[i];
        if (room.templateIndex < 0 || room.templateIndex >= static_cast<int>(templates.size())) { clear(); return false; }
        const RoomTemplate& t = templates[room.templateIndex];

        auto map = std::make_unique<win::MapLoader>();
        map->setColliderTagPrefix("room" + std::to_string(i) + "_");
        map->setCollisionSystem(m_collision);
        map->setWorldPhysics(m_physics);
        if (m_physics) map->getConfig().autoGenerateWorldPhysics = true;
        const int rotation = normalizeRotation(room.rotation);
        const sf::Vector2f size = placedSize(t, rotation, room.scale);
        sf::Vector2f origin = room.position;
        if (rotation == 90 || rotation == 180) origin.x += size.x;
        if (rotation == 180 || rotation == 270) origin.y += size.y;
        map->setScale(room.scale, room.scale);
        map->setRotation(static_cast<float>(rotation));
        map->setPosition(origin);
        if (!map->load(t.mapPath)) { clear(); return false; }

        if (closeOpenDoors) {
            for (size_t c = 0; c < t.connectors.size() && c < room.links.size(); ++c) {
                const sf::FloatRect& rect = t.connectors[c].rect;
                if (room.links[c] >= 0 || rect.size.x <= 0.f || rect.size.y <= 0.f) continue;
                win::CollisionData wall;
                wall.shape = win::CollisionShape::Box;
                wall.bounds = rect;
                wall.tag = "porte_fermee";
                map->addCustomCollision(wall);
            }
        }
        for (size_t c = 0; c < t.connectors.size() && c < room.links.size(); ++c) {
            DoorInfo info;
            info.room = i;
            info.connector = c;
            info.neighbor = room.links[c];
            info.door = placedConnector(t, c, rotation, room.scale);
            info.door.rect.position += room.position;
            info.door.anchor += room.position;
            m_doors.push_back(std::move(info));
        }
        m_templateIds.push_back(t.id);
        m_maps.push_back(std::move(map));
    }

    if (!m_handlers.empty()) {
        const auto handlers = m_handlers;
        for (size_t i = 0; i < m_maps.size(); ++i) {
            for (const auto& object : m_maps[i]->getObjects()) {
                const RoomObject placed{m_maps[i]->toWorldObject(object), i, m_templateIds[i]};
                for (const std::string& key : {object.type, std::string("*")}) {
                    const auto found = handlers.find(key);
                    if (found == handlers.end() || (key == "*" && object.type == "*")) continue;
                    for (const auto& handler : found->second) handler(placed);
                }
            }
        }
    }
    return true;
}

bool RoomMaps::buildNavMesh(win::Pathfinder& pathfinder, float agentRadius) const {
    if (m_maps.empty() || !(agentRadius > 0.f)) return false;

    std::vector<const win::MapLoader*> maps;
    sf::Vector2f minimum{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    sf::Vector2f maximum{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    for (const auto& map : m_maps) {
        maps.push_back(map.get());
        const sf::Vector2f size = map->getMapSize();
        const std::vector<sf::Vector2f> corners{
            map->toWorld({0.f, 0.f}), map->toWorld({size.x, 0.f}),
            map->toWorld(size), map->toWorld({0.f, size.y})
        };
        for (const auto& corner : corners) {
            minimum.x = std::min(minimum.x, corner.x);
            minimum.y = std::min(minimum.y, corner.y);
            maximum.x = std::max(maximum.x, corner.x);
            maximum.y = std::max(maximum.y, corner.y);
        }
    }

    const float extent = std::max(maximum.x - minimum.x, maximum.y - minimum.y);
    if (!(extent > 0.f)) return false;
    const float cell = std::max({agentRadius / 3.f, extent / 2000.f, 0.5f});
    win::NavMeshConfig config;
    config.cellSize = cell;
    config.cellHeight = cell;
    config.agentRadius = agentRadius;
    config.walkableRadius = agentRadius;
    config.agentHeight = cell * 8.f;
    config.walkableHeight = config.agentHeight;
    config.agentMaxClimb = cell;
    config.walkableClimb = cell;
    config.maxEdgeLen = cell * 40.f;
    return pathfinder.init(config) && pathfinder.buildFromMaps(maps);
}

void RoomMaps::render(sf::RenderWindow& window) {
    for (auto& map : m_maps) map->render(window);
}

void RoomMaps::renderCollisions(sf::RenderWindow& window) {
    for (auto& map : m_maps) map->renderCollisions(window);
}

std::vector<win::MapObject> RoomMaps::worldObjectsByType(const std::string& type) const {
    std::vector<win::MapObject> result;
    for (const auto& map : m_maps) {
        for (const win::MapObject& object : map->getObjectsByType(type))
            result.push_back(map->toWorldObject(object));
    }
    return result;
}

} // namespace win::Dungeon
