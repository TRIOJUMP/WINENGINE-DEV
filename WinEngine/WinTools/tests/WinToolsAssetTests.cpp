#include "win/Tools/WinToolsAssets.hpp"
#include "win/Animation/AnimFormat.hpp"
#include "win/AI/Pathfinder.hpp"
#include "win/Graphics/MapLoader.hpp"
#include "win/Gameplay/Dungeon.hpp"
#include <win/Effects/ParticleSystem.hpp>
#include <win/Entity/Entity.hpp>
#include <win/Entity/EntityManager.hpp>
#include <win/Input/InputManager.hpp>
#include "../editors/AnimEditor.hpp"
#include "../editors/WinToolsFileDialog.hpp"
#include "../editors/TiledMapWorkspace.hpp"
#include "WinToolsNavigationTests.hpp"
#include "../FrameExporter.hpp"

#include <SDL3/SDL.h>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

static_assert(!std::is_copy_constructible_v<win::InputManager>);
static_assert(!std::is_copy_assignable_v<win::InputManager>);
static_assert(!std::is_move_constructible_v<win::InputManager>);

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void testMapLoaderCollisionBackends() {
    win::Physics::CollisionSystem collisionSystem;
    win::Physics::WorldPhysics world;
    world.init(0.f, 0.f);
    world.setScale(1.f);

    win::MapLoader map;
    map.setCollisionSystem(&collisionSystem);
    map.setWorldPhysics(&world);

    win::MapLoaderConfig config;
    config.autoGenerateCollisions = true;
    config.autoGenerateWorldPhysics = true;
    map.setConfig(config);

    win::CollisionData box;
    box.shape = win::CollisionShape::Box;
    box.bounds = sf::FloatRect({10.f, 20.f}, {6.f, 4.f});
    box.tag = "box";
    map.addCustomCollision(box);
    check(!collisionSystem.hasCollider("box_0") &&
              world.exists("box_0") && world.getShapeCount("box_0") == 1,
          "both enabled map backends select WorldPhysics without duplicate registration");
    map.clearCollisions();

    config.collisionBackend = win::Physics::PhysicsBackend::CollisionSystem;
    map.setConfig(config);
    map.addCustomCollision(box);
    check(collisionSystem.hasCollider("box_0") && !world.exists("box_0"),
          "explicit map backend selection ignores the alternate backend flag");
    map.clearCollisions();

    config.collisionBackend = win::Physics::PhysicsBackend::Auto;
    config.autoGenerateWorldPhysics = false;
    map.setConfig(config);
    map.setPosition({100.f, 200.f});
    map.setScale({2.f, 3.f});
    map.setRotation(90.f);
    box.isTrigger = true;
    box.friction = 0.6f;
    map.addCustomCollision(box);
    auto* systemCollider = collisionSystem.getCollider("box_0");
    check(systemCollider != nullptr, "default map collision backend registers in CollisionSystem");
    check(std::abs(systemCollider->shape.size.x - 8.f) < 0.001f &&
              std::abs(systemCollider->shape.size.y - 18.f) < 0.001f,
          "map scale and quarter-turn rotation are applied to box dimensions");
    check(std::abs(systemCollider->shape.offset.x - 56.f) < 0.001f &&
              std::abs(systemCollider->shape.offset.y - 239.f) < 0.001f &&
              std::abs(systemCollider->shape.rotation) < 0.001f,
          "box center and map rotation are transformed consistently");
    check(systemCollider->isTrigger && systemCollider->bodyType == win::Physics::BodyType::Trigger &&
              std::abs(systemCollider->friction - 0.6f) < 0.001f,
          "CollisionSystem preserves trigger and material properties");
    map.setRotation(0.f);
    systemCollider = collisionSystem.getCollider("box_0");
    check(std::abs(systemCollider->shape.size.x - 12.f) < 0.001f &&
              std::abs(systemCollider->shape.size.y - 12.f) < 0.001f &&
              std::abs(systemCollider->shape.offset.x - 126.f) < 0.001f &&
              std::abs(systemCollider->shape.offset.y - 266.f) < 0.001f &&
              std::abs(systemCollider->shape.rotation) < 0.001f,
          "changing map rotation updates existing collision transforms");
    map.setRotation(90.f);
    map.clearCollisions();
    check(!collisionSystem.hasCollider("box_0"), "map cleanup removes its selected backend collider");

    map.setPosition({0.f, 0.f});
    map.setScale({1.f, 1.f});
    map.setRotation(0.f);
    win::CollisionData polygon;
    polygon.shape = win::CollisionShape::Polygon;
    polygon.points = {{10.f, 20.f}, {18.f, 20.f}, {18.f, 26.f}, {10.f, 26.f}};
    polygon.tag = "polygon";
    map.addCustomCollision(polygon);
    const auto* polygonCollider = collisionSystem.getCollider("polygon_0");
    check(polygonCollider && polygonCollider->shape.vertices.size() == 4 &&
              polygonCollider->shape.vertices[0] == sf::Vector2f(-4.f, -3.f) &&
              polygonCollider->shape.offset == sf::Vector2f(14.f, 23.f),
          "Tiled polygon points become centered engine shape vertices");

    map.setScale({2.f, 3.f});
    win::CollisionData circle;
    circle.shape = win::CollisionShape::Circle;
    circle.center = {20.f, 30.f};
    circle.radius = 4.f;
    circle.tag = "circle";
    map.addCustomCollision(circle);
    const auto* scaledCircle = collisionSystem.getCollider("circle_1");
    check(scaledCircle && scaledCircle->shape.type == win::Physics::CollisionShape::Polygon &&
              scaledCircle->shape.vertices.size() == 8 &&
              scaledCircle->shape.vertices.front() == sf::Vector2f(8.f, 0.f),
          "non-uniformly scaled circles convert to an engine-supported ellipse polygon");

    win::CollisionData concavePolygon;
    concavePolygon.shape = win::CollisionShape::Polygon;
    concavePolygon.points = {{0.f, 0.f}, {10.f, 0.f}, {5.f, 4.f}, {10.f, 10.f}, {0.f, 10.f}};
    concavePolygon.tag = "concave";
    map.addCustomCollision(concavePolygon);
    check(!collisionSystem.hasCollider("concave_2"),
          "CollisionSystem does not register unsupported concave polygons");
    map.clearCollisions();
    map.setPosition({100.f, 200.f});
    map.setScale({2.f, 3.f});
    map.setRotation(90.f);

    config.autoGenerateCollisions = false;
    config.autoGenerateWorldPhysics = true;
    map.setConfig(config);
    collisionSystem.addBox("world_box_0", {2.f, 2.f});
    map.addCustomCollision(box);
    check(world.exists("box_0") && world.getShapeCount("box_0") == 1,
          "WorldPhysics selection creates exactly one fixture");
    check(collisionSystem.hasCollider("world_box_0"),
          "map cleanup and registration do not remove colliders owned by another backend");

    win::CollisionData largePolygon;
    largePolygon.shape = win::CollisionShape::Polygon;
    largePolygon.tag = "large";
    for (int i = 0; i < 9; ++i) {
        const float angle = static_cast<float>(i) * (2.f * 3.14159265358979323846f / 9.f);
        largePolygon.points.push_back({20.f + std::cos(angle) * 10.f,
                                       20.f + std::sin(angle) * 10.f});
    }
    map.addCustomCollision(largePolygon);
    check(world.exists("large_1") && world.getShapeCount("large_1") == 9,
          "WorldPhysics respects Box2D's polygon vertex limit with contour edges");

    const b2BodyId body = world.getBody("box_0");
    std::vector<b2ShapeId> shapes(static_cast<std::size_t>(b2Body_GetShapeCount(body)));
    b2Body_GetShapes(body, shapes.data(), static_cast<int>(shapes.size()));
    check(shapes.size() == 1 && b2Shape_IsSensor(shapes.front()),
          "WorldPhysics maps triggers to Box2D sensors");
    const sf::Vector2f bodyPosition = world.getPosition("box_0");
    check(std::abs(bodyPosition.x - 56.f) < 0.01f &&
              std::abs(bodyPosition.y - 239.f) < 0.01f &&
              std::abs(world.getRotation("box_0")) < 0.01f,
          "WorldPhysics uses the same transformed box center and map rotation");

    map.clearCollisions();
    check(!world.exists("box_0") && collisionSystem.hasCollider("world_box_0"),
          "cleanup is limited to the backend that registered map geometry");
    collisionSystem.removeCollider("world_box_0");

    const auto mapPath = std::filesystem::temp_directory_path() / "wintools-map-loader-test.tmx";
    {
        std::ofstream file(mapPath);
        file << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<map version=\"1.10\" tiledversion=\"1.10.2\" orientation=\"orthogonal\" "
                "renderorder=\"right-down\" width=\"1\" height=\"1\" tilewidth=\"32\" "
                "tileheight=\"32\" infinite=\"0\" nextlayerid=\"2\" nextobjectid=\"2\">\n"
                "<objectgroup id=\"1\" name=\"Objects\">\n"
                "<object id=\"1\" name=\"Loaded\" type=\"collision\" x=\"8\" y=\"4\" "
                "width=\"16\" height=\"8\"/>\n"
                "</objectgroup>\n"
                "</map>\n";
    }
    win::MapLoader loadedMap;
    loadedMap.setCollisionSystem(&collisionSystem);
    loadedMap.setWorldPhysics(&world);
    loadedMap.setConfig(config);
    check(loadedMap.load(mapPath.u8string()), "load minimal Tiled collision fixture");
    check(world.exists("Loaded_0") && !collisionSystem.hasCollider("Loaded_0"),
          "WorldPhysics-only configuration generates Tiled object collisions on load");
    loadedMap.unload();
    std::filesystem::remove(mapPath);
}

void testTiledRuntimeObjectSaveRoundTrip() {
    const auto sourcePath = std::filesystem::temp_directory_path() /
                            "wintools-runtime-object-save.tmx";
    const auto outputPath = std::filesystem::temp_directory_path() /
                            "wintools-runtime-object-save-copy.tmx";
    {
        std::ofstream file(sourcePath);
        file << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<map version=\"1.10\" tiledversion=\"1.10.2\" orientation=\"orthogonal\" "
                "renderorder=\"right-down\" width=\"1\" height=\"1\" tilewidth=\"32\" "
                "tileheight=\"32\" infinite=\"0\" nextlayerid=\"2\" nextobjectid=\"2\">\n"
                "<objectgroup id=\"1\" name=\"Objects\">"
                "<object id=\"1\" name=\"Original\" type=\"marker\" x=\"8\" y=\"12\" "
                "width=\"4\" height=\"6\"/>"
                "</objectgroup></map>\n";
    }

    win::MapLoader source;
    check(source.load(sourcePath.u8string()), "load source map for runtime object saving");
    win::MapObject point;
    point.name = "Player";
    point.type = "winengine.entity";
    point.position = {44.25f, 19.5f};
    point.properties["entityType"] = "Player";
    point.properties["winengineRuntimeEntity"] = "true";
    win::MapObject rectangle;
    rectangle.name = "Enemy";
    rectangle.type = "winengine.entity";
    rectangle.position = {80.f, 96.f};
    rectangle.size = {12.f, 20.f};
    rectangle.rotation = 15.f;
    rectangle.visible = false;
    rectangle.properties["entityType"] = "Enemy";
    const std::vector<win::MapObject> runtimeObjects{point, rectangle};

    std::string error;
    check(source.saveRuntimeObjects(runtimeObjects, outputPath.u8string(), &error),
          "save runtime objects into a same-directory Tiled copy");
    check(error.empty(), "successful TMX save should clear the error output");
    win::MapLoader roundTrip;
    check(roundTrip.load(outputPath.u8string()), "load saved TMX copy");
    check(roundTrip.getObjects().size() == 3,
          "saved TMX should preserve original objects and add runtime objects");
    const auto& savedPoint = roundTrip.getObjects()[1];
    check(savedPoint.name == point.name && savedPoint.type == point.type &&
              std::abs(savedPoint.position.x - point.position.x) < 0.0001f &&
              std::abs(savedPoint.position.y - point.position.y) < 0.0001f &&
              savedPoint.getProperty("entityType") == "Player",
          "Tiled point object position and properties should survive a save/load round trip");
    const auto& savedRectangle = roundTrip.getObjects()[2];
    check(savedRectangle.name == rectangle.name && !savedRectangle.visible &&
              std::abs(savedRectangle.size.x - rectangle.size.x) < 0.0001f &&
              std::abs(savedRectangle.size.y - rectangle.size.y) < 0.0001f &&
              std::abs(savedRectangle.rotation - rectangle.rotation) < 0.0001f,
          "Tiled rectangle geometry, rotation, and visibility should survive a save/load round trip");

    check(!source.saveRuntimeObjects(runtimeObjects,
                                     (outputPath.parent_path() / "other" / outputPath.filename()).u8string(),
                                     &error) &&
              error.find("source map directory") != std::string::npos,
          "TMX save should reject another directory to avoid breaking relative asset paths");
    check(source.saveRuntimeObjects({point}, outputPath.u8string(), &error),
          "re-saving should replace, not duplicate, the reserved runtime object layer");
    win::MapLoader replaced;
    check(replaced.load(outputPath.u8string()) && replaced.getObjects().size() == 2,
          "re-saving should keep the source objects and replace old runtime objects");

    roundTrip.unload();
    replaced.unload();
    source.unload();
    std::filesystem::remove(sourcePath);
    std::filesystem::remove(outputPath);
}

void testTiledMapWorkspaceIntegratesRuntimeObjectSaving() {
    const auto mapPath = std::filesystem::temp_directory_path() /
                         "wintools-tiled-workspace-test.tmx";
    {
        std::ofstream file(mapPath);
        file << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<map version=\"1.10\" tiledversion=\"1.10.2\" orientation=\"orthogonal\" "
                "renderorder=\"right-down\" width=\"1\" height=\"1\" tilewidth=\"32\" "
                "tileheight=\"32\" infinite=\"0\" nextlayerid=\"2\" nextobjectid=\"2\">\n"
                "<objectgroup id=\"1\" name=\"Objects\">"
                "<object id=\"1\" name=\"Marker\" type=\"marker\" x=\"4\" y=\"8\" "
                "width=\"2\" height=\"2\"/>"
                "</objectgroup></map>\n";
    }

    win::tools::TiledMapWorkspace workspace;
    std::string error;
    check(!workspace.addEntity("Player", "Player", {10.f, 20.f}, &error) &&
              !error.empty(),
          "Tiled workspace should reject placements until a map is loaded");
    check(workspace.load(mapPath, &error) && error.empty() &&
              workspace.getMap().getObjects().size() == 1 &&
              workspace.getRuntimeEntities().empty(),
          "Tiled workspace should load existing map objects without treating them as runtime entities");
    check(workspace.addEntity("Player", "Player", {33.5f, 72.25f}, &error) &&
              workspace.getRuntimeEntities().size() == 1,
          "Tiled workspace should stage named runtime entities in map-local coordinates");
    check(!workspace.addEntity("Invalid", "", {0.f, 0.f}, &error) &&
              workspace.getRuntimeEntities().size() == 1,
          "invalid entity types should be rejected without changing the staged object list");
    check(!workspace.addEntity("Invalid", "Enemy",
                               {std::numeric_limits<float>::infinity(), 0.f}, &error) &&
              workspace.getRuntimeEntities().size() == 1,
          "non-finite placement coordinates should be rejected");
    check(workspace.save(&error) && error.empty(),
          "Tiled workspace should save through MapLoader's existing serializer");

    win::tools::TiledMapWorkspace reopened;
    check(reopened.load(mapPath, &error) && reopened.getRuntimeEntities().size() == 1 &&
              reopened.getMap().getObjects().size() == 2 &&
              win::isRuntimeEntityMapObject(reopened.getRuntimeEntities().front()) &&
              reopened.getRuntimeEntities().front().getProperty(
                  win::TiledRuntimeObjects::EntityTypeProperty) == "Player",
          "reopening a Tiled workspace should recover its runtime entity layer");
    check(reopened.save(&error), "saving an unchanged Tiled workspace should succeed");
    win::tools::TiledMapWorkspace savedAgain;
    check(savedAgain.load(mapPath, &error) &&
              savedAgain.getRuntimeEntities().size() == 1 &&
              savedAgain.getMap().getObjects().size() == 2,
          "reloading after a second save should not duplicate runtime entities on disk");
    check(!reopened.load(mapPath.parent_path() / "missing-tiled-workspace-test.tmx", &error) &&
              !reopened.isLoaded() && reopened.getRuntimeEntities().empty(),
          "a failed map load should clear the workspace instead of retaining stale map state");

    std::filesystem::remove(mapPath);
}

void testParticleCircleColliderUsesDiameter() {
    win::Physics::CollisionSystem collisionSystem;
    collisionSystem.init(sf::FloatRect({-100.f, -100.f}, {200.f, 200.f}));
    win::Effects::ParticleSystem particles;
    particles.setCollisionSystem(&collisionSystem);
    particles.addEmitter("circle");
    auto config = particles.getConfig("circle");
    config.emissionRate = 0.f;
    config.startSize = 8.f;
    config.endSize = 8.f;
    config.physics.enabled = true;
    config.physics.useCollisionSystem = true;
    config.physics.collisionTag = "particle-circle";
    particles.setConfig("circle", config);
    particles.burst("circle", 1);

    const auto* collider = collisionSystem.getCollider("particle-circle_1");
    check(collider && collider->shape.size == sf::Vector2f(16.f, 16.f),
          "circle particle colliders should use the rendered particle diameter");
    particles.clear();
}

void testTiledRoomIntegration() {
    const auto mapPath = std::filesystem::temp_directory_path() / "wintools-room-map-test.tmx";
    {
        std::ofstream file(mapPath);
        file << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<map version=\"1.10\" tiledversion=\"1.10.2\" orientation=\"orthogonal\" "
                "renderorder=\"right-down\" width=\"1\" height=\"1\" tilewidth=\"32\" "
                "tileheight=\"32\" infinite=\"0\" nextlayerid=\"2\" nextobjectid=\"3\">\n"
                "<properties>"
                "<property name=\"tags\" value=\"cave, common\"/>"
                "<property name=\"allow\" value=\"cave\"/>"
                "<property name=\"rotations\" value=\"0, 180\"/>"
                "</properties>"
                "<objectgroup id=\"1\" name=\"Objects\">"
                "<object id=\"1\" name=\"EastDoor\" type=\"door\" x=\"28\" y=\"12\" "
                "width=\"4\" height=\"8\"><properties>"
                "<property name=\"dir\" value=\"E\"/>"
                "<property name=\"tag\" value=\"stone\"/>"
                "</properties></object>"
                "<object id=\"2\" name=\"Spawn\" type=\"spawn\" x=\"8\" y=\"8\" "
                "width=\"4\" height=\"4\"/>"
                "</objectgroup></map>\n";
    }

    win::Dungeon::RoomTemplate room;
    room.id = "cave";
    room.mapPath = mapPath.string();
    std::string error;
    check(win::Dungeon::readTemplate(room, &error), "read Tiled room template");
    check(room.rotations == std::vector<int>({0, 180}) &&
              room.tags == std::vector<std::string>({"cave", "common"}) &&
              room.allow == std::vector<std::string>({"cave"}) &&
              room.connectors.size() == 1 && room.connectors.front().tags ==
                  std::vector<std::string>({"stone"}),
          "Tiled room and connector properties feed the generator");

    win::Dungeon::LayoutParams params;
    params.roomCount = 2;
    params.seed = 17;
    const auto layout = win::Dungeon::generateLayout({room}, params);
    check(layout.complete && layout.rooms.size() == 2 &&
              layout.rooms[1].rotation == 180 &&
              layout.rooms[1].position == sf::Vector2f(32.f, 0.f) &&
              layout.rooms[0].links[0] == 1 && layout.rooms[1].links[0] == 0,
          "rotated Tiled connectors produce a connected, non-overlapping layout");

    win::Dungeon::RoomMaps rooms;
    int objectCallbacks = 0;
    rooms.onObjectType("spawn", [&](const win::Dungeon::RoomObject& object) {
        ++objectCallbacks;
        check(object.object.position.x >= 0.f && object.object.position.y >= 0.f,
              "room object callbacks receive world coordinates");
    });
    check(rooms.build(layout, {room}), "load the generated room layout");
    check(rooms.size() == 2 && rooms.doors().size() == 2 &&
              rooms.doors()[0].neighbor == 1 && rooms.doors()[1].neighbor == 0 &&
              objectCallbacks == 2,
          "RoomMaps exposes linked doors and dispatches typed objects after loading");
    const auto spawns = rooms.worldObjectsByType("spawn");
    check(spawns.size() == 2 && spawns[0].position == sf::Vector2f(8.f, 8.f) &&
              spawns[1].position == sf::Vector2f(52.f, 20.f),
          "RoomMaps object queries apply each map's rotation and translation");

    win::Pathfinder pathfinder;
    check(rooms.buildNavMesh(pathfinder, 1.f) &&
              pathfinder.findPath({16.f, 16.f}, {48.f, 16.f}).success,
          "a shared navmesh connects the transformed room maps");
    check(!pathfinder.isWalkable({std::numeric_limits<float>::quiet_NaN(), 16.f}) &&
              !pathfinder.isWalkable({16.f, std::numeric_limits<float>::quiet_NaN()}),
          "walkability queries reject non-finite coordinates instead of querying the origin");
    rooms.clear();
    check(rooms.size() == 0 && rooms.doors().empty(),
          "clearing RoomMaps removes maps and derived door metadata");
    std::filesystem::remove(mapPath);
}

void testPathfinderRejectsMalformedGeometry() {
    win::Pathfinder pathfinder;
    check(pathfinder.init(), "Pathfinder should initialize for geometry validation");

    const std::vector<sf::Vector3f> vertices = {
        {0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}
    };
    check(!pathfinder.buildFromGeometry(vertices, {0, 1}),
          "Pathfinder should reject incomplete triangle index lists");
    check(!pathfinder.buildFromGeometry(vertices, {0, 1, 3}),
          "Pathfinder should reject indices outside the vertex array");
    auto nonFiniteVertices = vertices;
    nonFiniteVertices[1].x = std::numeric_limits<float>::infinity();
    check(!pathfinder.buildFromGeometry(nonFiniteVertices, {0, 1, 2}),
          "Pathfinder should reject non-finite geometry before passing it to Recast");
}

void testAnimEditorInteractionHelpers() {
    using namespace win::tools::detail;

    const WorkspaceTransform transform{{200.f, 100.f}, {2.f, -3.f}, 20.f};
    const sf::Vector2f screen = transform.worldToScreen({4.f, 5.f});
    const sf::Vector2f world = transform.screenToWorld(screen);
    check(std::abs(world.x - 4.f) < 0.001f &&
              std::abs(world.y - 5.f) < 0.001f,
          "workspace world/screen transforms are inverse");
    const sf::Vector2f delta = screenDeltaToWorld({40.f, -20.f}, 20.f);
    check(std::abs(delta.x - 2.f) < 0.001f &&
              std::abs(delta.y + 1.f) < 0.001f,
          "screen drag delta converts to world units");
    check(snapToGrid(-3.f, 4) == -4.f, "grid snap rounds negative coordinates");
    win::AnimFrame timedFrame;
    timedFrame.duration = 0.15f;
    check(std::abs(playbackFrameDuration(timedFrame, 17) - 1.f / 17.f) < 0.0001f,
          "custom FPS produces the requested per-frame duration");
    check(playbackFrameDuration(timedFrame, 0) == timedFrame.duration,
          "clip timing mode preserves authored frame durations");

    const win::AnimBox start{win::AnimBoxType::Hurt, -3, -11, 6, 5};
    const win::AnimBox moved = moveBoxByDelta(start, {2.2f, -1.8f}, true, 1);
    check(moved.x == -1 && moved.y == -13 && moved.w == 6 && moved.h == 5,
          "box move snaps its position while preserving its size");
    const win::AnimBox freeMove = moveBoxByDelta(start, {1.6f, -1.2f}, false, 8);
    check(freeMove.x == -1 && freeMove.y == -12 &&
              freeMove.w == 6 && freeMove.h == 5,
          "box movement remains pixel-precise with snapping disabled");
    const win::AnimBox untouched = moveBoxByDelta(start, {}, true, 4);
    check(untouched.x == start.x && untouched.y == start.y,
          "click without movement does not snap an existing box");
    const win::AnimBox resized = resizeBoxByDelta(start, 2, {1.6f, 2.4f}, true, 2);
    check(resized.x == -3 && resized.y == -11 &&
              resized.w == 7 && resized.h == 7,
          "box resize snaps the dragged corner and preserves the opposite corner");
    const win::AnimBox freeResize = resizeBoxByDelta(start, 0, {2.f, 2.f}, false, 1);
    check(freeResize.x == -1 && freeResize.y == -9 &&
              freeResize.w == 4 && freeResize.h == 3,
          "box resize remains available without snapping");
    const win::AnimBox untouchedResize = resizeBoxByDelta(start, 2, {}, true, 4);
    check(untouchedResize.x == start.x && untouchedResize.y == start.y &&
              untouchedResize.w == start.w && untouchedResize.h == start.h,
          "clicking a resize handle without dragging does not snap the box");
    const sf::Vector2f pivot = moveFramePivotByDelta(
        {0.5f, 0.5f}, {3.f, -5.f}, {16, 20}, true, 2);
    check(pivot.x == 0.375f && pivot.y == 0.8f,
          "dragging the sprite moves its saved pivot on the configured grid");
    const sf::Vector2f freePivot = moveFramePivotByDelta(
        {0.5f, 0.5f}, {3.f, -5.f}, {16, 20}, false, 2);
    check(std::abs(freePivot.x - 0.3125f) < 0.0001f &&
              std::abs(freePivot.y - 0.75f) < 0.0001f,
          "sprite pivot drag remains pixel-precise without grid snapping");
    check(moveFramePivotByDelta({0.25f, 0.75f}, {1.f, 1.f}, {}, true, 1).x == 0.25f,
          "sprite pivot drag ignores invalid frame dimensions");
    const sf::Vector2f untouchedPivot = moveFramePivotByDelta(
        {0.3f, 0.31f}, {}, {16, 20}, true, 4);
    check(untouchedPivot.x == 0.3f && untouchedPivot.y == 0.31f,
          "clicking the sprite without dragging does not snap its pivot");

    UndoRedoHistory<int> history;
    history.pushUndo(1);
    int restored = 0;
    check(history.undo(2, restored) && restored == 1,
          "undo restores the previous state");
    check(history.redo(1, restored) && restored == 2,
          "redo restores the later state");
    history.pushUndo(3);
    check(!history.canRedo(), "new edits clear the redo branch");
}

void testAnimationDialogsAndBasePreset() {
    const std::filesystem::path sourceDirectory =
        std::filesystem::path(__FILE__).parent_path().parent_path();
    const std::filesystem::path presetPath =
        sourceDirectory / "samples" / "idle.anim.json";
    check(std::filesystem::exists(presetPath),
          "the bundled Idle base animation preset is available");

    win::tools::AnimEditor editor;
    win::tools::WinToolsFileDialogRequest request{
        win::tools::WinToolsFileDialogKind::OpenAnimation, {}
    };
    bool pickerCalled = false;
    bool selectedPathLoaded = false;
    const win::tools::WinToolsFileDialogProvider fakePicker =
        [&](const win::tools::WinToolsFileDialogRequest& received,
            std::string*) -> std::optional<std::filesystem::path> {
            pickerCalled = true;
            check(received.kind == win::tools::WinToolsFileDialogKind::OpenAnimation,
                  "Open animation requests the correct file dialog");
            return presetPath;
        };
    std::string error;
    check(win::tools::chooseAndHandleFile(
              fakePicker, request,
              [&](const std::filesystem::path& selected, std::string* loadError) {
                  selectedPathLoaded = selected == presetPath;
                  return editor.loadFile(selected, loadError);
              },
              &error) &&
              pickerCalled && selectedPathLoaded && editor.hasClip(),
          "a fake file picker can drive the same open-animation path as the UI");

    bool cancellationHandlerCalled = false;
    const win::tools::WinToolsFileDialogProvider cancelledPicker =
        [](const win::tools::WinToolsFileDialogRequest&,
           std::string*) -> std::optional<std::filesystem::path> {
            return std::nullopt;
        };
    check(!win::tools::chooseAndHandleFile(
              cancelledPicker, request,
              [&](const std::filesystem::path&, std::string*) {
                  cancellationHandlerCalled = true;
                  return true;
              },
              &error) &&
              !cancellationHandlerCalled && error.empty(),
          "cancelling the file picker leaves the workspace unchanged");

    win::AnimClip originalPreset;
    check(win::LoadAnimClip(presetPath.u8string(), originalPreset, &error) &&
              originalPreset.name == "idle" && originalPreset.frames.size() == 2,
          "the Idle base preset contains its original two-frame animation");
    check(editor.createFromPreset(presetPath, &error) &&
              editor.hasClip() && editor.requiresSaveAs(),
          "new animation starts from the bundled preset and requires Save As");
    check(!editor.saveFile(&error) && !error.empty(),
          "saving a new preset-based animation cannot overwrite the bundled preset");

    const auto outputPath = std::filesystem::temp_directory_path() /
        ("wintools-base-animation-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
         ".anim.json");
    check(editor.saveFileAs(outputPath, &error) && !editor.requiresSaveAs(),
          "Save As creates a separate animation from the base preset");
    win::AnimClip savedClip;
    check(win::LoadAnimClip(outputPath.u8string(), savedClip, &error) &&
              savedClip.name == "New Animation" &&
              savedClip.frames.size() == originalPreset.frames.size(),
          "the saved animation keeps the base frames under a new animation name");
    std::filesystem::path savedSheet = std::filesystem::u8path(savedClip.sheet);
    if (savedSheet.is_relative()) {
        savedSheet = outputPath.parent_path() / savedSheet;
    }
    std::error_code canonicalError;
    const auto resolvedSheet = std::filesystem::weakly_canonical(
        savedSheet, canonicalError);
    check(!canonicalError && std::filesystem::exists(resolvedSheet),
          "Save As keeps the base preset's spritesheet reference valid");
    win::AnimClip presetAfterSave;
    check(win::LoadAnimClip(presetPath.u8string(), presetAfterSave, &error) &&
              presetAfterSave.name == "idle" &&
              presetAfterSave.frames.size() == originalPreset.frames.size(),
          "creating and saving a new animation leaves the bundled preset unchanged");
    std::filesystem::remove(outputPath);
}

void testTiledMapViewportNavigation() {
    win::tools::TiledMapViewport viewport;
    viewport.configure(sf::FloatRect({100.f, 40.f}, {600.f, 400.f}),
                       {1000.f, 500.f});
    const sf::Vector2f worldPoint{275.f, 180.f};
    const sf::Vector2f screenPoint = viewport.worldToScreen(worldPoint);
    const sf::Vector2f roundTrip = viewport.screenToWorld(screenPoint);
    check(std::abs(roundTrip.x - worldPoint.x) < 0.001f &&
              std::abs(roundTrip.y - worldPoint.y) < 0.001f,
          "Tiled map viewport screen/world coordinates are inverse");
    check(viewport.contains(viewport.worldToScreen({0.f, 0.f})),
          "the Tiled map origin starts inside the fitted viewport");

    const sf::Vector2f zoomAnchorWorld{220.f, 160.f};
    const sf::Vector2f zoomAnchorScreen = viewport.worldToScreen(zoomAnchorWorld);
    viewport.zoomAt(zoomAnchorScreen, 1.5f);
    const sf::Vector2f afterZoom = viewport.worldToScreen(zoomAnchorWorld);
    check(std::abs(afterZoom.x - zoomAnchorScreen.x) < 0.001f &&
              std::abs(afterZoom.y - zoomAnchorScreen.y) < 0.001f,
          "wheel zoom keeps the map point under the pointer fixed");

    const sf::Vector2f beforePan = viewport.worldToScreen(worldPoint);
    viewport.panBy({30.f, -12.f});
    const sf::Vector2f afterPan = viewport.worldToScreen(worldPoint);
    check(std::abs(afterPan.x - beforePan.x - 30.f) < 0.001f &&
              std::abs(afterPan.y - beforePan.y + 12.f) < 0.001f,
          "map pan moves the coordinate axes and objects together");
    const sf::Vector2f origin = viewport.worldToScreen({0.f, 0.f});
    const sf::Vector2f originRoundTrip = viewport.screenToWorld(origin);
    check(std::abs(originRoundTrip.x) < 0.001f &&
              std::abs(originRoundTrip.y) < 0.001f,
          "the Tiled map origin and X/Y axes share the viewport transform");
    viewport.reset();
    check(viewport.getZoom() == 1.f && viewport.getPan() == sf::Vector2f{} &&
              std::abs(viewport.screenToWorld(viewport.worldToScreen(worldPoint)).x -
                       worldPoint.x) < 0.001f,
          "Reset Tiled view restores fit-to-map navigation");
}

void testEntityWorldPhysicsBinding() {
    win::Physics::WorldPhysics world;
    world.init(0.f, 0.f);
    world.setScale(1.f);

    win::Animation animation;
    animation.name = "bound";
    animation.frameWidth = 20;
    animation.frameHeight = 10;
    animation.frameCount = 2;
    animation.frameTime = 0.1f;
    animation.duration = 0.2f;
    animation.customFrameTimes = {0.1f, 0.1f};
    animation.frameRects = {
        sf::IntRect({0, 0}, {20, 10}),
        sf::IntRect({20, 0}, {20, 10})
    };
    win::SpriteFrame frame0;
    frame0.rect = animation.frameRects[0];
    frame0.pivot = {0.5f, 0.5f};
    win::SpriteFrame frame1 = frame0;
    frame1.rect = animation.frameRects[1];
    animation.cutFrames = {frame0, frame1};

    win::AnimationFrameCollider solid;
    solid.name = "torso";
    solid.semantic = "collision";
    solid.shape.type = win::Physics::CollisionShape::Box;
    solid.shape.offset = {2.f, 1.f};
    solid.shape.size = {6.f, 4.f};
    win::AnimationFrameCollider point;
    point.name = "attack_point";
    point.semantic = "hitbox";
    point.shape.type = win::Physics::CollisionShape::Point;
    point.shape.offset = {9.f, 4.f};
    point.shape.size = {2.f, 2.f};
    point.shape.point = {1.f, 1.f};
    animation.frameColliders = {{solid}, {point}};

    win::Entity entity;
    entity.setPosition({100.f, 50.f});
    entity.setScale({2.f, 3.f});
    entity.addAnimation(animation);
    entity.playAnimation(animation.name);

    win::Physics::BodyConfig bodyConfig;
    bodyConfig.type = win::Physics::Box2DBodyType::Dynamic;
    bodyConfig.gravityScale = 0.f;
    check(entity.bindWorldPhysics(world, bodyConfig), "bind entity to Box2D");
    const std::string bodyTag = entity.getWorldPhysicsBodyTag();
    check(world.getShapeCount(bodyTag) == 1, "initial animation frame creates one fixture");

    const b2BodyId body = world.getBody(bodyTag);
    std::vector<b2ShapeId> shapeIds(
        static_cast<std::size_t>(b2Body_GetShapeCount(body)));
    b2Body_GetShapes(body, shapeIds.data(), static_cast<int>(shapeIds.size()));
    const b2Polygon polygon = b2Shape_GetPolygon(shapeIds.front());
    float minX = polygon.vertices[0].x;
    float maxX = polygon.vertices[0].x;
    float minY = polygon.vertices[0].y;
    float maxY = polygon.vertices[0].y;
    for (int i = 1; i < polygon.count; ++i) {
        minX = std::min(minX, polygon.vertices[i].x);
        maxX = std::max(maxX, polygon.vertices[i].x);
        minY = std::min(minY, polygon.vertices[i].y);
        maxY = std::max(maxY, polygon.vertices[i].y);
    }
    check(std::abs(minX + 16.f) < 0.01f && std::abs(maxX + 4.f) < 0.01f &&
              std::abs(minY + 12.f) < 0.01f && std::abs(maxY) < 0.01f,
          "fixture uses frame pivot and entity scale in local coordinates");

    std::vector<win::Physics::Box2DContact> contacts;
    world.setContactListener([&contacts](const win::Physics::Box2DContact& contact) {
        contacts.push_back(contact);
    });
    win::Physics::BodyConfig obstacleConfig;
    obstacleConfig.position = {92.f, 44.f};
    world.createBody("binding_test_obstacle", obstacleConfig);
    win::Physics::ShapeConfig obstacleShape;
    obstacleShape.size = {10.f, 10.f};
    obstacleShape.colliderName = "wall";
    obstacleShape.semantic = "collision";
    world.addBox("binding_test_obstacle", obstacleShape);
    world.step(0.01f);
    check(!contacts.empty() &&
              (contacts.front().colliderNameA == "torso" ||
               contacts.front().colliderNameB == "torso"),
          "Box2D contacts preserve animation collider names");
    world.destroyBody("binding_test_obstacle");

    entity.setPosition({100.f, 50.f});
    entity.setVelocity({10.f, 0.f});
    world.step(0.1f);
    entity.syncWorldPhysics();
    check(entity.getPosition().x > 100.f, "Box2D movement syncs back to Entity");

    entity.update(0.11f);
    check(world.getShapeCount(bodyTag) == 1, "frame changes replace the fixture set");
    std::vector<b2ShapeId> pointShapeIds(
        static_cast<std::size_t>(b2Body_GetShapeCount(body)));
    b2Body_GetShapes(body, pointShapeIds.data(), static_cast<int>(pointShapeIds.size()));
    check(b2Shape_IsSensor(pointShapeIds.front()),
          "point colliders become non-blocking sensor circles");
    const b2Circle pointCircle = b2Shape_GetCircle(pointShapeIds.front());
    check(std::abs(pointCircle.radius - 1.5f) < 0.01f,
          "point sensor uses the configured one-pixel diameter and entity scale");
    std::vector<win::Physics::Box2DContact> sensorContacts;
    world.setTriggerContactListener(
        [&sensorContacts](const win::Physics::Box2DContact& contact) {
            sensorContacts.push_back(contact);
        });
    win::Physics::BodyConfig visitorConfig;
    visitorConfig.position = world.getPosition(bodyTag);
    world.createBody("point_event_visitor", visitorConfig);
    win::Physics::ShapeConfig visitorShape;
    visitorShape.size = {2.f, 2.f};
    world.addBox("point_event_visitor", visitorShape);
    world.step(0.01f);
    check(!sensorContacts.empty() &&
              (sensorContacts.front().colliderNameA == "attack_point" ||
               sensorContacts.front().colliderNameB == "attack_point") &&
              (sensorContacts.front().semanticA == "hitbox" ||
               sensorContacts.front().semanticB == "hitbox"),
          "sensor callbacks preserve collider names and semantics");
    world.destroyBody("point_event_visitor");

    win::Entity movedEntity(std::move(entity));
    check(movedEntity.isWorldPhysicsBound() &&
              movedEntity.getWorldPhysicsBodyTag() == bodyTag,
          "moving a bound entity transfers its Box2D body ownership");
    movedEntity.unbindWorldPhysics();
    check(!world.exists(bodyTag), "unbind destroys the Box2D body");
    check(movedEntity.getPosition().x > 100.f, "unbind preserves the last Box2D position");

    win::Entity legacyEntity;
    legacyEntity.setVelocity({10.f, 0.f});
    legacyEntity.update(0.1f);
    check(std::abs(legacyEntity.getPosition().x - 1.f) < 0.01f,
          "unbound entities retain legacy movement");

    win::EntityManager manager;
    win::Entity& managedEntity = manager.createEntity("manager_bound");
    managedEntity.setPosition({20.f, 20.f});
    check(managedEntity.bindWorldPhysics(world, bodyConfig),
          "EntityManager entity can bind to WorldPhysics");
    win::Physics::ShapeConfig managedShape;
    managedShape.size = {2.f, 2.f};
    world.addBox(managedEntity.getWorldPhysicsBodyTag(), managedShape);
    managedEntity.setVelocity({10.f, 0.f});
    world.step(0.1f);
    manager.syncWorldPhysics();
    check(managedEntity.getPosition().x > 20.f,
          "EntityManager synchronizes bound transforms after the physics step");
    manager.remove("manager_bound");
    check(world.getBodyCount() == 0,
          "EntityManager removal releases the bound Box2D body");
}

void testEntityManagerPhysicsBackendSelection() {
    win::Physics::WorldPhysics world;
    world.init(0.f, 0.f);
    world.setScale(1.f);
    win::Physics::CollisionSystem collisions;
    collisions.setResolveCollisions(true);

    win::EntityManager manager;
    win::Entity& entity = manager.createEntity("backend_entity");
    entity.setCollisionBox({2.f, 2.f});
    entity.setPosition({0.f, 0.f});
    entity.setVelocity({10.f, 0.f});

    check(manager.setPhysicsBackend(win::Physics::PhysicsBackend::WorldPhysics, &world),
          "manager selects WorldPhysics explicitly");
    const std::string bodyTag = entity.getWorldPhysicsBodyTag();
    check(world.exists(bodyTag) && world.getShapeCount(bodyTag) == 1 &&
              !collisions.hasCollider(entity.getCollisionSystemColliderTag()),
          "WorldPhysics selection binds the entity only to Box2D");
    manager.update(0.1f);
    check(manager.stepPhysics(0.1f) && entity.getPosition().x > 0.f,
          "manager step advances and synchronizes its selected WorldPhysics backend");

    win::Physics::Collider* wall = collisions.addBox(
        "backend_wall", {2.f, 20.f}, {5.f, 0.f}, win::Physics::BodyType::Static);
    check(wall != nullptr, "CollisionSystem static wall is created");
    check(manager.setPhysicsBackend(
              win::Physics::PhysicsBackend::CollisionSystem, nullptr, &collisions),
          "manager switches exclusively to CollisionSystem");
    check(!world.exists(bodyTag) &&
              collisions.hasCollider(entity.getCollisionSystemColliderTag()),
          "switching backends releases the old Box2D body and creates one CollisionSystem collider");
    int physicsContacts = 0;
    manager.setOnCollision([&physicsContacts](win::Entity&, win::Entity&) {
        ++physicsContacts;
    });
    win::Entity& lateEntity = manager.createEntity("backend_late_entity");
    lateEntity.setCollisionBox({1.f, 1.f});
    check(lateEntity.isCollisionSystemBound() &&
              collisions.hasCollider(lateEntity.getCollisionSystemColliderTag()),
          "entities added after backend selection join the selected system");
    manager.remove("backend_late_entity");

    entity.setPosition({0.f, 0.f});
    entity.setVelocity({10.f, 0.f});
    manager.update(0.5f);
    check(manager.stepPhysics(0.5f), "manager steps the selected CollisionSystem once");
    check(entity.getPosition().x < 4.f,
          "CollisionSystem movement resolves the entity against the static map collider");
    check(physicsContacts == 0,
          "manager does not report map-only contacts as entity-to-entity callbacks");
    win::Entity& overlappingEntity = manager.createEntity("physics_overlap");
    overlappingEntity.setCollisionBox({1.f, 1.f});
    overlappingEntity.setPosition(entity.getPosition());
    manager.update(1.f / 60.f);
    check(manager.stepPhysics(1.f / 60.f) && physicsContacts == 1 &&
              manager.getCollisions().size() == 1,
          "manager reports CollisionSystem contacts between managed entities");
    manager.remove("physics_overlap");

    int legacyCollisions = 0;
    check(manager.setPhysicsBackend(win::Physics::PhysicsBackend::Legacy),
          "manager returns to the legacy backend");
    check(!collisions.hasCollider(entity.getCollisionSystemColliderTag()) &&
              !manager.stepPhysics(0.1f),
          "legacy selection removes external colliders and does not step a solver");
    manager.setOnCollision([&legacyCollisions](win::Entity&, win::Entity&) {
        ++legacyCollisions;
    });
    win::Entity& second = manager.createEntity("legacy_overlap");
    second.setCollisionBox({2.f, 2.f});
    second.setPosition(entity.getPosition());
    manager.checkCollisions();
    check(legacyCollisions == 1,
          "legacy pairwise collision callbacks remain active after backend switching");
}

void testInputManagerCorrections() {
    win::InputManager input;

    input.startTextInput(1);
    input.handleEvents(sf::Event(sf::Event::TextEntered{U'é'}));
    check(input.getText() == "é", "text input counts UTF-8 codepoints rather than bytes");
    input.handleEvents(sf::Event(sf::Event::TextEntered{U'A'}));
    check(input.getText() == "é", "text input enforces its codepoint limit");
    input.setText("éé");
    check(input.getText() == "é", "setText does not truncate inside a UTF-8 character");
    input.handleEvents(sf::Event(sf::Event::TextEntered{U'\b'}));
    check(input.getText().empty(), "backspace removes one complete UTF-8 codepoint");
    input.startTextInput(2);
    input.handleEvents(sf::Event(sf::Event::TextEntered{static_cast<char32_t>(0x1F984)}));
    check(input.getText() == std::string("\xF0\x9F\xA6\x84"),
          "text input encodes supplementary Unicode codepoints as UTF-8");
    input.handleEvents(sf::Event(sf::Event::MouseMoved{{12, 34}}));
    check(input.getMousePosition() == sf::Vector2i(12, 34),
          "mouse position uses coordinates relative to the owning window");

    const auto xboxMapping = input.getXboxMapping();
    check(xboxMapping.actions.at("LB") ==
              static_cast<unsigned int>(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) &&
              xboxMapping.actions.at("Back") ==
                  static_cast<unsigned int>(SDL_GAMEPAD_BUTTON_BACK),
          "Xbox mapping uses SDL's standardized button indices");
    const auto playStationMapping = input.getPlayStationMapping();
    check(playStationMapping.actions.at("Touchpad") ==
              static_cast<unsigned int>(SDL_GAMEPAD_BUTTON_TOUCHPAD),
          "PlayStation touchpad maps to SDL's touchpad button");

    win::ReplayFrame frame;
    frame.deltaTime = 0.02f;
    win::TimedInput keyboard;
    keyboard.isKeyboard = true;
    keyboard.key = sf::Keyboard::Key::Space;
    keyboard.isPressed = true;
    frame.inputs.push_back(keyboard);
    win::TimedInput leftStick;
    leftStick.gamepadId = 0;
    leftStick.gamepadAxis = win::GamepadAxis::LeftX;
    leftStick.axisValue = 75.f;
    leftStick.isGamepadAxis = true;
    frame.inputs.push_back(leftStick);
    win::TimedInput dpad;
    dpad.gamepadId = 0;
    dpad.gamepadAxis = win::GamepadAxis::DpadX;
    dpad.axisValue = -100.f;
    dpad.isGamepadAxis = true;
    frame.inputs.push_back(dpad);
    win::InputEvent keyPressed;
    keyPressed.type = win::InputEvent::Type::KeyPressed;
    keyPressed.code = static_cast<int>(sf::Keyboard::Key::Space);
    frame.events.push_back(keyPressed);
    win::ReplayFrame releaseFrame;
    releaseFrame.deltaTime = 0.03f;
    win::InputEvent keyReleased;
    keyReleased.type = win::InputEvent::Type::KeyReleased;
    keyReleased.code = static_cast<int>(sf::Keyboard::Key::Space);
    releaseFrame.events.push_back(keyReleased);
    nlohmann::json replay;
    replay["targetFrameTime"] = frame.deltaTime;
    replay["frames"] = nlohmann::json::array({frame.toJson(), releaseFrame.toJson()});
    check(input.loadReplayFromJsonString(replay.dump()), "load replay containing gamepad axes");
    input.startPlayback();
    input.update(frame.deltaTime);
    check(input.isKeyPressed(sf::Keyboard::Key::Space),
          "replay applies key press transitions on frame boundaries");
    check(input.isGamepadConnected(0) && std::abs(input.getLeftX(0) - 75.f) < 0.001f,
          "replay restores gamepad connectivity and analog axis state");
    check(std::abs(input.getLeftStick(0).x - ((0.75f - 0.15f) / 0.85f)) < 0.001f,
          "radial deadzone rescales stick values outside the deadzone");
    check(input.isDpadLeftPressed(0), "replay restores D-pad transition state");
    input.update(0.01f);
    check(!input.isKeyPressed(sf::Keyboard::Key::Space),
          "replay does not repeat pressed transitions before the next recorded frame");
    input.update(0.02f);
    check(input.isKeyReleased(sf::Keyboard::Key::Space) && !input.isGamepadConnected(0),
          "replay applies key releases and gamepad disconnects");

    auto slotZeroProfile = input.getXboxMapping();
    slotZeroProfile.actions["confirm"] = SDL_GAMEPAD_BUTTON_SOUTH;
    input.setGamepadMapping(0, slotZeroProfile);
    auto slotOneProfile = input.getPlayStationMapping();
    slotOneProfile.actions["confirm"] = SDL_GAMEPAD_BUTTON_EAST;
    input.setGamepadMapping(1, slotOneProfile);
    input.setGamepadAxisMapping(0, win::GamepadAxis::LeftX, win::GamepadAxis::RightY, true);
    input.setGamepadAxisMapping(1, win::GamepadAxis::LeftX, win::GamepadAxis::LeftY);
    input.bindButton("confirm", SDL_GAMEPAD_BUTTON_GUIDE);

    win::ReplayFrame profileFrame;
    profileFrame.deltaTime = 0.01f;
    win::TimedInput slotZeroButton;
    slotZeroButton.isGamepad = true;
    slotZeroButton.gamepadId = 0;
    slotZeroButton.gamepadButton = SDL_GAMEPAD_BUTTON_SOUTH;
    slotZeroButton.isPressed = true;
    profileFrame.inputs.push_back(slotZeroButton);
    win::TimedInput slotOneButton = slotZeroButton;
    slotOneButton.gamepadId = 1;
    slotOneButton.gamepadButton = SDL_GAMEPAD_BUTTON_EAST;
    profileFrame.inputs.push_back(slotOneButton);
    win::TimedInput slotZeroAxis;
    slotZeroAxis.isGamepadAxis = true;
    slotZeroAxis.gamepadId = 0;
    slotZeroAxis.gamepadAxis = win::GamepadAxis::RightY;
    slotZeroAxis.axisValue = -40.f;
    profileFrame.inputs.push_back(slotZeroAxis);
    win::TimedInput slotOneAxis = slotZeroAxis;
    slotOneAxis.gamepadId = 1;
    slotOneAxis.gamepadAxis = win::GamepadAxis::LeftY;
    slotOneAxis.axisValue = 22.f;
    profileFrame.inputs.push_back(slotOneAxis);
    nlohmann::json profileReplay;
    profileReplay["targetFrameTime"] = profileFrame.deltaTime;
    profileReplay["frames"] = nlohmann::json::array({profileFrame.toJson()});
    check(input.loadReplayFromJsonString(profileReplay.dump()),
          "load replay for independent gamepad profiles");
    input.startPlayback();
    input.update(profileFrame.deltaTime);
    check(input.isGamepadActionPressed("confirm", 0) &&
              input.isGamepadActionPressed("confirm", 1),
          "action queries use each slot's selected profile before the global fallback");
    check(std::abs(input.getLeftX(0) - 40.f) < 0.001f &&
              std::abs(input.getLeftX(1) - 22.f) < 0.001f,
          "axis profiles support independent source selection and inversion per slot");
    check(input.getDefaultMapping("XInput Controller").gamepadId == "generic",
          "SDL device names do not automatically select an application profile");

    win::InputManager historicalComboInput;
    win::TimedInput historicalKey;
    historicalKey.isKeyboard = true;
    historicalKey.key = sf::Keyboard::Key::A;
    historicalKey.isPressed = true;
    check(historicalComboInput.injectInput(historicalKey),
          "accept a valid logical keyboard input");
    historicalComboInput.update(1.f / 60.f);
    bool historicalComboTriggered = false;
    auto& historyCombo = historicalComboInput.createCombo("history", "history");
    historicalComboInput.addKeyElement(historyCombo, sf::Keyboard::Key::A);
    historyCombo.onTrigger = [&historicalComboTriggered] { historicalComboTriggered = true; };
    historicalComboInput.update(1.f / 60.f);
    check(!historicalComboTriggered,
          "new combos do not consume input history recorded before registration");
    historicalKey.isPressed = false;
    check(historicalComboInput.injectInput(historicalKey),
          "queue an injected key release");
    historicalComboInput.update(1.f / 60.f);
    historicalKey.isPressed = true;
    check(historicalComboInput.injectInput(historicalKey),
          "queue a fresh injected key press");
    historicalComboInput.update(1.f / 60.f);
    check(historicalComboTriggered,
          "a registered combo consumes newly injected input");

    win::InputManager injectedInput;
    injectedInput.handleEvents(sf::Event(sf::Event::FocusLost{}));
    int injectedKeyPressedCallbacks = 0;
    int injectedKeyReleasedCallbacks = 0;
    int injectedAnyKeyCallbacks = 0;
    win::InputCallbacks injectedCallbacks;
    injectedCallbacks.onKeyPressed = [&](sf::Keyboard::Key) {
        ++injectedKeyPressedCallbacks;
    };
    injectedCallbacks.onKeyReleased = [&](sf::Keyboard::Key) {
        ++injectedKeyReleasedCallbacks;
    };
    injectedCallbacks.onAnyKey = [&](const std::string&) {
        ++injectedAnyKeyCallbacks;
    };
    injectedInput.setCallbacks(injectedCallbacks);
    win::TimedInput injectedKey;
    injectedKey.isKeyboard = true;
    injectedKey.key = sf::Keyboard::Key::B;
    injectedKey.isPressed = true;
    check(injectedInput.injectInput(injectedKey), "inject a logical key press");
    injectedInput.update(1.f / 60.f);
    check(injectedInput.isKeyPressed(sf::Keyboard::Key::B),
          "injected keys affect logical pressed state");
    check(injectedInput.getPendingEvents().empty() &&
              injectedKeyPressedCallbacks == 0 &&
              injectedKeyReleasedCallbacks == 0 &&
              injectedAnyKeyCallbacks == 0,
          "injected keys do not emit physical events or keyboard callbacks");
    injectedInput.update(1.f / 60.f);
    check(injectedInput.isKeyHeld(sf::Keyboard::Key::B),
          "injected held state persists through the next update");
    check(injectedInput.getPendingEvents().empty() &&
              injectedKeyPressedCallbacks == 0 &&
              injectedKeyReleasedCallbacks == 0 &&
              injectedAnyKeyCallbacks == 0,
          "held injected state remains silent to physical events and callbacks");
    injectedKey.isPressed = false;
    check(injectedInput.injectInput(injectedKey), "inject a logical key release");
    injectedInput.update(1.f / 60.f);
    check(injectedInput.isKeyReleased(sf::Keyboard::Key::B),
          "injected key releases produce the logical release edge");
    check(injectedInput.getPendingEvents().empty() &&
              injectedKeyPressedCallbacks == 0 &&
              injectedKeyReleasedCallbacks == 0 &&
              injectedAnyKeyCallbacks == 0,
          "injected releases do not emit physical events or keyboard callbacks");
    win::TimedInput invalidInjection;
    invalidInjection.isKeyboard = true;
    invalidInjection.isMouse = true;
    check(!injectedInput.injectInput(invalidInjection),
          "reject ambiguous input injections");

    win::InputManager multiInputCombo;
    bool mouseComboTriggered = false;
    auto& mouseCombo = multiInputCombo.createCombo("mouse", "mouse");
    multiInputCombo.addMouseButtonElement(mouseCombo, sf::Mouse::Button::Right);
    mouseCombo.onTrigger = [&mouseComboTriggered] { mouseComboTriggered = true; };
    win::TimedInput injectedMouse;
    injectedMouse.isMouse = true;
    injectedMouse.mouseButton = sf::Mouse::Button::Right;
    injectedMouse.isPressed = true;
    check(multiInputCombo.injectInput(injectedMouse), "inject mouse-button input");
    multiInputCombo.update(1.f / 60.f);
    check(mouseComboTriggered, "mouse-button inputs can complete combos");

    win::InputManager gamepadComboInput;
    bool gamepadComboTriggered = false;
    auto& gamepadCombo = gamepadComboInput.createCombo("gamepad", "gamepad");
    gamepadComboInput.addGamepadButtonElement(gamepadCombo, 1, 3);
    gamepadCombo.onTrigger = [&gamepadComboTriggered] { gamepadComboTriggered = true; };
    win::TimedInput injectedGamepadButton;
    injectedGamepadButton.isGamepad = true;
    injectedGamepadButton.gamepadId = 1;
    injectedGamepadButton.gamepadButton = 3;
    injectedGamepadButton.isPressed = true;
    check(gamepadComboInput.injectInput(injectedGamepadButton),
          "inject gamepad input without a physical controller");
    gamepadComboInput.update(1.f / 60.f);
    check(gamepadComboTriggered && gamepadComboInput.isButtonPressed(3, 1) &&
              gamepadComboInput.isGamepadConnected(1),
          "injected gamepad buttons complete combos and expose logical state");

    win::InputManager wheelComboInput;
    bool wheelComboTriggered = false;
    auto& wheelCombo = wheelComboInput.createCombo("wheel", "wheel");
    wheelComboInput.addMouseWheelElement(
        wheelCombo, sf::Mouse::Wheel::Vertical, 1);
    wheelCombo.onTrigger = [&wheelComboTriggered] { wheelComboTriggered = true; };
    win::TimedInput injectedWheel;
    injectedWheel.isMouseWheel = true;
    injectedWheel.mouseWheel = sf::Mouse::Wheel::Vertical;
    injectedWheel.wheelDelta = 1.f;
    injectedWheel.isPressed = true;
    check(wheelComboInput.injectInput(injectedWheel), "inject mouse-wheel input");
    wheelComboInput.update(1.f / 60.f);
    check(wheelComboTriggered, "mouse-wheel inputs can complete directional combos");
    check(win::ComboElement::fromJson(wheelCombo.sequence.front().toJson()).type ==
              win::ComboElement::Type::MouseWheel,
          "mouse-wheel combo bindings survive JSON serialization");

    win::InputManager directionInput;
    win::DirectionBinding directionBinding;
    directionBinding.keyboardKeys[0] = sf::Keyboard::Key::W;
    directionBinding.keyboardKeys[1] = sf::Keyboard::Key::S;
    directionBinding.keyboardKeys[2] = sf::Keyboard::Key::A;
    directionBinding.keyboardKeys[3] = sf::Keyboard::Key::D;
    directionInput.setDirectionBinding(directionBinding);
    win::TimedInput injectedUp;
    injectedUp.isKeyboard = true;
    injectedUp.key = sf::Keyboard::Key::W;
    injectedUp.isPressed = true;
    check(directionInput.injectInput(injectedUp), "inject configured keyboard direction");
    directionInput.update(1.f / 60.f);
    check(directionInput.getCurrentDirection() == win::Direction8Way::Up,
          "direction bindings accept configurable keyboard keys");
    directionInput.clearInjectedInputs();
    directionBinding.useKeyboard = false;
    directionBinding.gamepadId = 1;
    directionBinding.useDpad = true;
    directionBinding.useLeftStick = false;
    directionInput.setDirectionBinding(directionBinding);
    win::TimedInput injectedDpad;
    injectedDpad.isGamepadAxis = true;
    injectedDpad.gamepadId = 1;
    injectedDpad.gamepadAxis = win::GamepadAxis::DpadX;
    injectedDpad.axisValue = 80.f;
    check(directionInput.injectInput(injectedDpad), "inject direction from gamepad slot one");
    directionInput.update(1.f / 60.f);
    check(directionInput.getCurrentDirection() == win::Direction8Way::Right,
          "direction bindings can select a nonzero gamepad slot and D-pad");
    directionBinding.useDpad = false;
    directionBinding.useLeftStick = true;
    directionInput.setDirectionBinding(directionBinding);
    win::TimedInput injectedStick;
    injectedStick.isGamepadAxis = true;
    injectedStick.gamepadId = 1;
    injectedStick.gamepadAxis = win::GamepadAxis::LeftY;
    injectedStick.axisValue = -20.f;
    check(directionInput.injectInput(injectedStick), "inject a configurable left-stick direction");
    directionInput.update(1.f / 60.f);
    check(directionInput.getCurrentDirection() == win::Direction8Way::Up,
          "configurable left-stick directions retain the raw deadzone threshold");
    const auto directionPath = std::filesystem::temp_directory_path() /
        ("wintools-direction-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".ini");
    check(directionInput.saveBindingsToIni(directionPath.string()),
          "save configurable direction bindings alongside keyboard bindings");
    win::InputManager restoredDirection;
    check(restoredDirection.loadBindingsFromIni(directionPath.string()) &&
              restoredDirection.getDirectionBinding().gamepadId == 1 &&
              !restoredDirection.getDirectionBinding().useKeyboard &&
              restoredDirection.getDirectionBinding().keyboardKeys[0] ==
                  sf::Keyboard::Key::W,
          "direction binding configuration round-trips through the compatible INI file");
    std::filesystem::remove(directionPath);

    win::InputManager remappingInput;
    remappingInput.bind("jump", sf::Keyboard::Key::Space);
    remappingInput.startKeyboardRemapping("jump");
    remappingInput.handleEvents(
        sf::Event(sf::Event::KeyPressed{sf::Keyboard::Key::L}));
    check(!remappingInput.isKeyboardRemapping(),
          "keyboard remapping captures a key-pressed event and exits capture mode");
    const auto remapPath = std::filesystem::temp_directory_path() /
        ("wintools-remap-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".ini");
    check(remappingInput.saveBindingsToIni(remapPath.string()),
          "save captured keyboard remapping");
    win::InputManager restoredRemapping;
    check(restoredRemapping.loadBindingsFromIni(remapPath.string()),
          "load keyboard remapping from the existing bindings INI format");
    win::TimedInput remappedKey;
    remappedKey.isKeyboard = true;
    remappedKey.key = sf::Keyboard::Key::L;
    remappedKey.isPressed = true;
    check(restoredRemapping.injectInput(remappedKey), "inject restored remapped key");
    restoredRemapping.update(1.f / 60.f);
    check(restoredRemapping.isActionPressed("jump"),
          "saved keyboard remapping restores action queries");
    std::filesystem::remove(remapPath);

    win::InputManager shortcutInput;
    bool shortcutCallbackInvoked = false;
    shortcutInput.bindShortcut(win::KeyShortcut::Ctrl_C,
                               [&shortcutCallbackInvoked] { shortcutCallbackInvoked = true; });
    shortcutInput.bindEditorShortcuts();
    win::TimedInput ctrlKey;
    ctrlKey.isKeyboard = true;
    ctrlKey.key = sf::Keyboard::Key::LControl;
    ctrlKey.isPressed = true;
    win::TimedInput cKey = ctrlKey;
    cKey.key = sf::Keyboard::Key::C;
    check(shortcutInput.injectInput(ctrlKey) && shortcutInput.injectInput(cKey),
          "inject a shortcut chord");
    shortcutInput.update(1.f / 60.f);
    check(shortcutInput.isShortcutPressed(win::KeyShortcut::Ctrl_C),
          "common shortcuts remain queryable without placeholder log callbacks");
    check(shortcutCallbackInvoked,
          "preset shortcut registration preserves a caller's real callback");

    win::InputManager replayInput;
    win::ReplayFrame validReplayFrame;
    validReplayFrame.deltaTime = 1.f / 60.f;
    nlohmann::json validReplay;
    validReplay["frames"] = nlohmann::json::array({validReplayFrame.toJson()});
    check(replayInput.loadReplayFromJsonString(validReplay.dump()),
          "load a valid replay before checking failed-load preservation");
    check(!replayInput.loadReplayFromJsonString(R"({"frames":[null]})") &&
              replayInput.getTotalReplayFrames() == 1,
          "malformed replay JSON fails without destroying the previously loaded replay");
    check(!replayInput.saveReplay(std::filesystem::temp_directory_path().string()),
          "replay save reports a filesystem write failure");
    check(!replayInput.exportReplayToJson(std::filesystem::temp_directory_path().string()),
          "JSON replay export propagates the save failure");
    replayInput.startRecording();
    win::TimedInput replayKey;
    replayKey.isKeyboard = true;
    replayKey.key = sf::Keyboard::Key::R;
    replayKey.isPressed = true;
    check(replayInput.injectInput(replayKey), "inject a key during replay recording");
    replayInput.update(1.f / 60.f);
    replayInput.stopRecording();
    const auto replayPath = std::filesystem::temp_directory_path() /
        ("wintools-replay-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
    check(replayInput.saveReplay(replayPath.string()),
          "saveReplay reports a successful replay write");
    win::InputManager replayPlayback;
    check(replayPlayback.loadReplay(replayPath.string()),
          "load the replay saved from injected input");
    replayPlayback.startPlayback();
    replayPlayback.update(1.f / 60.f);
    check(replayPlayback.isKeyPressed(sf::Keyboard::Key::R),
          "recorded injected state replays deterministically");
    std::filesystem::remove(replayPath);

    win::InputManager mergedSettings;
    mergedSettings.bind("existing", sf::Keyboard::Key::A);
    bool preservedComboCallback = false;
    auto& preservedCombo = mergedSettings.createCombo("preserved", "preserved");
    preservedCombo.onTrigger = [&preservedComboCallback] { preservedComboCallback = true; };
    const auto overlayPath = std::filesystem::temp_directory_path() /
        ("wintools-input-overlay-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".ini");
    CSimpleIniA overlayIni;
    overlayIni.SetUnicode();
    overlayIni.SetLongValue("Bindings", "additional", static_cast<int>(sf::Keyboard::Key::D));
    overlayIni.SetLongValue("Combos", "count", 1);
    overlayIni.SetValue("Combo_0", "id", "preserved");
    overlayIni.SetValue("Combo_0", "name", "preserved");
    overlayIni.SetLongValue("Combo_0", "elementCount", 1);
    win::ComboElement persistedWheel;
    persistedWheel.type = win::ComboElement::Type::MouseWheel;
    persistedWheel.mouseWheel = sf::Mouse::Wheel::Horizontal;
    persistedWheel.wheelSign = -1;
    persistedWheel.toIni(overlayIni, "Combo_0", 0);
    check(overlayIni.SaveFile(overlayPath.string().c_str()) >= 0 &&
              mergedSettings.loadBindingsFromIni(overlayPath.string()) &&
              mergedSettings.loadCombosFromIni(overlayPath.string()),
          "load binding and combo settings from an overlay INI");
    CSimpleIniA mergedDocument;
    mergedDocument.SetUnicode();
    mergedSettings.toIni(mergedDocument);
    mergedSettings.fromIni(mergedDocument);
    mergedSettings.getCombo("preserved")->onTrigger();
    win::TimedInput retainedKey;
    retainedKey.isKeyboard = true;
    retainedKey.isPressed = true;
    retainedKey.key = sf::Keyboard::Key::A;
    win::TimedInput additionalKey = retainedKey;
    additionalKey.key = sf::Keyboard::Key::D;
    check(mergedSettings.injectInput(retainedKey) &&
              mergedSettings.injectInput(additionalKey),
          "inject keys to verify merged action bindings");
    mergedSettings.update(1.f / 60.f);
    check(preservedComboCallback &&
              mergedSettings.getCombo("preserved")->sequence.front().type ==
                  win::ComboElement::Type::MouseWheel &&
              mergedSettings.getCombo("preserved")->sequence.front().wheelSign == -1 &&
              mergedSettings.isActionPressed("existing") &&
              mergedSettings.isActionPressed("additional"),
          "INI overlays preserve code bindings and combo callbacks while adding multimodal combo settings");
    std::filesystem::remove(overlayPath);

    const auto iniPath = std::filesystem::temp_directory_path() /
        ("wintools-input-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".ini");
    CSimpleIniA ini;
    ini.SetUnicode();
    check(ini.SetValue("Unrelated", "keep", "preserved") >= 0 &&
              ini.SaveFile(iniPath.string().c_str()) >= 0,
          "create shared input settings file");
    input.bind("jump", sf::Keyboard::Key::Space);
    check(!input.rumbleGamepad(8, 0, 0, 0), "rumble rejects invalid gamepad IDs");
    check(input.saveBindingsToIni(iniPath.string()), "save input bindings");
    CSimpleIniA savedIni;
    savedIni.SetUnicode();
    check(savedIni.LoadFile(iniPath.string().c_str()) >= 0 &&
              std::string(savedIni.GetValue("Unrelated", "keep", "")) == "preserved",
          "saving bindings preserves unrelated INI sections");

    win::GamepadMapping customMapping;
    customMapping.name = "Sparse mapping";
    customMapping.actions["confirm"] = SDL_GAMEPAD_BUTTON_SOUTH;
    input.setGamepadMapping(4, customMapping);
    check(input.saveGamepadMappings(iniPath.string()), "save a sparse gamepad mapping");
    input.clearGamepadMapping(0);
    input.clearGamepadMapping(1);
    input.clearGamepadMapping(4);
    check(input.loadGamepadMappings(iniPath.string()), "load a sparse gamepad mapping");
    check(input.getGamepadMapping(4).actions.at("confirm") ==
              static_cast<unsigned int>(SDL_GAMEPAD_BUTTON_SOUTH),
          "gamepad mapping persistence preserves non-contiguous slot IDs");
    const auto loadedSlotZero = input.getGamepadMapping(0);
    const auto loadedSlotOne = input.getGamepadMapping(1);
    check(loadedSlotZero.name == "Xbox Controller" &&
              loadedSlotZero.actions.at("confirm") == SDL_GAMEPAD_BUTTON_SOUTH &&
              loadedSlotZero.axes[static_cast<size_t>(win::GamepadAxis::LeftX)].source ==
                  win::GamepadAxis::RightY &&
              loadedSlotZero.axes[static_cast<size_t>(win::GamepadAxis::LeftX)].inverted,
          "mapping persistence restores a slot's selected actions and axis configuration");
    check(loadedSlotOne.name == "PlayStation Controller" &&
              loadedSlotOne.actions.at("confirm") == SDL_GAMEPAD_BUTTON_EAST &&
              loadedSlotOne.axes[static_cast<size_t>(win::GamepadAxis::LeftX)].source ==
                  win::GamepadAxis::LeftY &&
              !loadedSlotOne.axes[static_cast<size_t>(win::GamepadAxis::LeftX)].inverted,
          "mapping persistence keeps a second slot's profile independent");

    const auto legacyPath = iniPath.string() + ".legacy";
    CSimpleIniA legacyIni;
    legacyIni.SetUnicode();
    legacyIni.SetValue("Gamepad_3", "name", "Legacy profile");
    legacyIni.SetLongValue("Gamepad_3", "confirm", SDL_GAMEPAD_BUTTON_SOUTH);
    check(legacyIni.SaveFile(legacyPath.c_str()) >= 0 &&
              input.loadGamepadMappings(legacyPath),
          "load gamepad mappings from the legacy INI format");
    const auto legacyMapping = input.getGamepadMapping(3);
    check(legacyMapping.name == "Legacy profile" &&
              legacyMapping.actions.at("confirm") == SDL_GAMEPAD_BUTTON_SOUTH &&
              legacyMapping.axes[static_cast<size_t>(win::GamepadAxis::LeftX)].source ==
                  win::GamepadAxis::LeftX &&
              !legacyMapping.axes[static_cast<size_t>(win::GamepadAxis::LeftX)].inverted,
          "legacy mappings default missing axis configuration to identity");
    std::filesystem::remove(iniPath);
    std::filesystem::remove(legacyPath);
}

} // namespace

int main() {
    using namespace win::tools;

    tests::testWinToolsStartsAtHomeAndKeepsDestinationsSeparate();
    check(!AnimEditor{}.hasClip(),
          "the animation workspace should not load a clip before the user opens it");
    testAnimEditorInteractionHelpers();
    testAnimationDialogsAndBasePreset();
    testTiledMapViewportNavigation();
    testMapLoaderCollisionBackends();
    testTiledRuntimeObjectSaveRoundTrip();
    testTiledMapWorkspaceIntegratesRuntimeObjectSaving();
    testParticleCircleColliderUsesDiameter();
    testTiledRoomIntegration();
    testPathfinderRejectsMalformedGeometry();
    testEntityWorldPhysicsBinding();
    testEntityManagerPhysicsBackendSelection();
    testInputManagerCorrections();

    const auto animFormatPath =
        std::filesystem::temp_directory_path() / "wintools-anim-format-test.anim.json";
    win::AnimClip animClip;
    animClip.name = "boxes";
    animClip.sheet = "sheet.png";
    animClip.loop = true;
    win::AnimFrame animFrame;
    animFrame.w = 16;
    animFrame.h = 20;
    animFrame.duration = 0.1f;
    animFrame.pivotX = 0.5f;
    animFrame.pivotY = 1.f;
    animFrame.boxes = {
        {win::AnimBoxType::Hurt, -3, -10, 12, 18},
        {win::AnimBoxType::Hit, 4, -8, 7, 6},
        {win::AnimBoxType::Collision, -2, -4, 10, 9}
    };
    animClip.frames.push_back(animFrame);
    std::string animFormatError;
    check(win::SaveAnimClip(animFormatPath.u8string(), animClip, &animFormatError),
          "save animation clip with boxes");
    win::AnimClip loadedAnimClip;
    check(win::LoadAnimClip(animFormatPath.u8string(), loadedAnimClip, &animFormatError),
          "load animation clip with boxes");
    check(loadedAnimClip.frames.size() == 1, "animation clip frame count");
    check(loadedAnimClip.frames[0].boxes.size() == 3, "animation clip box count");
    check(loadedAnimClip.frames[0].boxes[0].type == win::AnimBoxType::Hurt &&
              loadedAnimClip.frames[0].boxes[0].x == -3 &&
              loadedAnimClip.frames[0].boxes[0].y == -10 &&
              loadedAnimClip.frames[0].boxes[0].w == 12 &&
              loadedAnimClip.frames[0].boxes[0].h == 18,
          "hurt box round-trip");
    check(loadedAnimClip.frames[0].boxes[1].type == win::AnimBoxType::Hit &&
              loadedAnimClip.frames[0].boxes[1].x == 4 &&
              loadedAnimClip.frames[0].boxes[1].y == -8 &&
              loadedAnimClip.frames[0].boxes[1].w == 7 &&
              loadedAnimClip.frames[0].boxes[1].h == 6,
          "hit box round-trip");
    check(loadedAnimClip.frames[0].boxes[2].type == win::AnimBoxType::Collision &&
              loadedAnimClip.frames[0].boxes[2].x == -2 &&
              loadedAnimClip.frames[0].boxes[2].y == -4 &&
              loadedAnimClip.frames[0].boxes[2].w == 10 &&
              loadedAnimClip.frames[0].boxes[2].h == 9,
          "collision box round-trip");
    {
        std::ofstream legacy(animFormatPath, std::ios::binary | std::ios::trunc);
        legacy << R"({"version":1,"name":"legacy","sheet":"sheet.png","loop":false,"frames":[{"x":0,"y":0,"w":16,"h":20,"duration":0.1,"pivotX":0.5,"pivotY":1.0,"tags":[]}]})";
    }
    check(win::LoadAnimClip(animFormatPath.u8string(), loadedAnimClip, &animFormatError),
          "load legacy animation clip without boxes");
    check(loadedAnimClip.frames.size() == 1 &&
              loadedAnimClip.frames[0].boxes.empty(),
          "legacy frame defaults to no boxes");
    check(win::SaveAnimClip(animFormatPath.u8string(), loadedAnimClip, &animFormatError),
          "save legacy animation clip with empty boxes");
    check(win::LoadAnimClip(animFormatPath.u8string(), loadedAnimClip, &animFormatError) &&
              loadedAnimClip.frames[0].boxes.empty(),
          "legacy empty boxes survive save and reload");
    std::filesystem::remove(animFormatPath);

    AnimationDocument animation;
    animation.clipName = "walk";
    animation.tags = {"movement", "jump"};
    animation.spriteSheet = "sprites/hero.png";
    AnimationFrameData frame;
    frame.name = "step";
    frame.rect = sf::IntRect({4, 8}, {16, 20});
    frame.duration = 0.075f;
    frame.pivot = {0.25f, 0.9f};
    frame.shapes.push_back({"hurtbox", sf::FloatRect({1.f, 2.f}, {12.f, 16.f})});
    frame.shapes.back().name = "Torso hurt";
    animation.frames.push_back(frame);

    std::string error;
    AnimationDocument decodedAnimation;
    check(decodedAnimation.fromJson(animation.toJson(), &error), "animation JSON round-trip");
    check(decodedAnimation.frames.size() == 1, "animation frame count");
    check(decodedAnimation.frames[0].rect.position.x == 4, "animation frame rectangle");
    check(decodedAnimation.frames[0].duration == frame.duration, "frame duration");
    check(decodedAnimation.frames[0].shapes[0].semantic == "hurtbox", "shape semantic");
    check(decodedAnimation.frames[0].shapes[0].name == "Torso hurt",
          "named collider round-trip");
    check(decodedAnimation.tags == animation.tags, "animation tags round-trip");
    win::Animation runtimeAnimation;
    check(decodedAnimation.toRuntimeAnimation(runtimeAnimation, &error),
          "convert animation to engine runtime");
    check(runtimeAnimation.texturePath == animation.spriteSheet, "runtime spritesheet path");
    check(runtimeAnimation.tags == animation.tags, "runtime animation tags");
    check(runtimeAnimation.frameRects[0] == frame.rect, "runtime frame rectangle");
    check(runtimeAnimation.customFrameTimes[0] == frame.duration, "runtime frame timing");
    check(runtimeAnimation.frameColliders.size() == 1 &&
              runtimeAnimation.frameColliders[0].size() == 1 &&
              runtimeAnimation.frameColliders[0][0].name == "Torso hurt" &&
              runtimeAnimation.frameColliders[0][0].semantic == "hurtbox",
          "runtime animation retains named frame colliders");
    win::Animation restoredRuntimeAnimation;
    restoredRuntimeAnimation.fromJson(runtimeAnimation.toJson());
    check(restoredRuntimeAnimation.tags == animation.tags,
          "runtime animation tag JSON round-trip");
    check(restoredRuntimeAnimation.frameColliders[0][0].name == "Torso hurt",
          "runtime animation collider JSON round-trip");
    win::Animation legacyRuntimeAnimation;
    legacyRuntimeAnimation.fromJson(nlohmann::json{{"name", "legacy"}});
    check(legacyRuntimeAnimation.frameColliders.empty(),
          "legacy runtime animation JSON defaults to no colliders");

    auto invalidAnimation = animation;
    invalidAnimation.frames[0].rect.size.x = 0;
    check(!invalidAnimation.validate(&error), "reject invalid frame rectangle");
    invalidAnimation = animation;
    invalidAnimation.tags.push_back("");
    check(!invalidAnimation.validate(&error), "reject empty animation tag");

    auto legacyJson = animation.toJson();
    legacyJson["version"] = 1;
    legacyJson.erase("tags");
    AnimationDocument legacyAnimation;
    check(legacyAnimation.fromJson(legacyJson, &error), "load version 1 animation document");
    check(legacyAnimation.tags.empty(), "legacy animation has no tags");
    auto versionTwoJson = animation.toJson();
    versionTwoJson["version"] = 2;
    for (auto& frameJson : versionTwoJson["frames"]) {
        for (auto& shapeJson : frameJson["shapes"]) {
            shapeJson.erase("name");
        }
    }
    AnimationDocument versionTwoAnimation;
    check(versionTwoAnimation.fromJson(versionTwoJson, &error),
          "load version 2 animation document without collider names");
    check(versionTwoAnimation.frames[0].shapes[0].name == "Collider 1",
          "legacy shapes receive stable display names");

    PaletteAsset palette;
    palette.name = "alternate";
    palette.mode = PaletteMode::Shader;
    palette.colors[7] = sf::Color(240, 20, 60, 255);
    PaletteAsset decodedPalette;
    check(decodedPalette.fromJson(palette.toJson(), &error), "palette JSON round-trip");
    check(decodedPalette.mode == PaletteMode::Shader, "palette mode");
    check(decodedPalette.colors[7] == sf::Color(240, 20, 60, 255), "palette color");
    auto invalidPalette = palette;
    invalidPalette.colors.clear();
    check(!invalidPalette.validate(&error), "reject empty palette");
    AnimationProject project;
    project.name = "hero";
    project.clips = {animation, animation};
    project.clips[1].clipName = "jump";
    project.palettes = {palette};
    AnimationProject decodedProject;
    check(decodedProject.fromJson(project.toJson(), &error),
          "animation project JSON round-trip");
    check(decodedProject.clips.size() == 2, "animation project retains multiple clips");
    check(decodedProject.clips[1].clipName == "jump", "animation project clip name");
    check(decodedProject.palettes.size() == 1, "animation project retains named palettes");
    auto duplicateClipProject = project;
    duplicateClipProject.clips[1].clipName = duplicateClipProject.clips[0].clipName;
    check(!duplicateClipProject.validate(&error), "reject duplicate animation clip names");
    EntityDocument entity;
    entity.name = "hero";
    entity.animationProject = "../animations/hero.wtproject.json";
    entity.defaultClip = "jump";
    EntityDocument decodedEntity;
    check(decodedEntity.fromJson(entity.toJson(), &error),
          "entity document JSON round-trip");
    check(decodedEntity.name == "hero", "entity document retains its name");
    check(decodedEntity.animationProject == entity.animationProject,
          "entity document retains its project reference");
    check(decodedEntity.defaultClip == "jump", "entity document retains its default clip");
    auto invalidEntity = entity;
    invalidEntity.animationProject.clear();
    check(!invalidEntity.validate(&error),
          "reject entity default clip without an animation project");
    sf::Image cutterImage({10u, 8u}, sf::Color::White);
    sf::Texture cutterTexture;
    check(cutterTexture.loadFromImage(cutterImage), "create cutter test texture");
    win::SpriteSheetCutter cutter;
    check(cutter.loadFromTexture(cutterTexture), "load cutter test texture");
    win::SpriteSheetCutterConfig cutterConfig;
    cutterConfig.mode = win::SpriteSheetCutterConfig::CutMode::Grid;
    cutterConfig.frameWidth = 10;
    cutterConfig.frameHeight = 4;
    cutterConfig.rows = 2;
    cutterConfig.cols = 1;
    cutterConfig.autoDetectByAlpha = false;
    cutterConfig.removeEmptyFrames = false;
    cutter.setConfig(cutterConfig);
    cutter.cut();
    check(cutter.getFrameCount() == 2, "two requested grid rows produce two frames");
    cutterConfig.frameWidth = 5;
    cutterConfig.frameHeight = 8;
    cutterConfig.rows = 1;
    cutterConfig.cols = 2;
    cutter.setConfig(cutterConfig);
    cutter.cut();
    check(cutter.getFrameCount() == 2, "two requested grid columns produce two frames");
    cutterConfig.frameWidth = 5;
    cutterConfig.frameHeight = 4;
    cutterConfig.rows = 2;
    cutterConfig.cols = 2;
    cutter.setConfig(cutterConfig);
    cutter.cut();
    check(cutter.getFrameCount() == 4, "two rows and columns produce four frames");
    cutterConfig.frameWidth = 10;
    cutterConfig.frameHeight = 8;
    cutter.setConfig(cutterConfig);
    cutter.cut();
    check(cutter.getFrameCount() == 4,
          "explicit grid counts adapt stale full-sheet cell dimensions");
    const auto cutterJsonPath = std::filesystem::temp_directory_path() /
        ("winengine-cutter-invalid-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
    {
        std::ofstream invalidCutterJson(cutterJsonPath);
        invalidCutterJson << R"({"frames":[{"x":"not-an-integer"}]})";
    }
    check(!cutter.importFromJson(cutterJsonPath.string()) && cutter.getFrameCount() == 4,
          "sprite-sheet import should reject malformed frames without throwing or replacing existing frames");
    std::filesystem::remove(cutterJsonPath);

    for (int type = static_cast<int>(win::Physics::CollisionShape::Box);
         type <= static_cast<int>(win::Physics::CollisionShape::Point); ++type) {
        FrameShape physicsShape;
        physicsShape.semantic = "hurtbox";
        physicsShape.bounds = sf::FloatRect({2.f, 3.f}, {8.f, 12.f});
        physicsShape.collision.type = static_cast<win::Physics::CollisionShape>(type);
        physicsShape.collision.size = physicsShape.bounds.size;
        physicsShape.collision.offset = physicsShape.bounds.position;
        physicsShape.collision.radius = 4.f;
        physicsShape.collision.capsuleRadius = 4.f;
        physicsShape.collision.capsuleHeight = 12.f;
        physicsShape.collision.vertices = {{0.f, 0.f}, {8.f, 0.f}, {4.f, 12.f}};
        physicsShape.collision.start = {0.f, 6.f};
        physicsShape.collision.end = {8.f, 6.f};
        physicsShape.collision.point = {4.f, 6.f};
        FrameShape decodedShape;
        decodedShape.fromJson(physicsShape.toJson());
        check(decodedShape.collision.type == physicsShape.collision.type,
              "physics collision shape type round-trip");
        check(decodedShape.collision.vertices == physicsShape.collision.vertices,
              "physics polygon vertices round-trip");
        check(decodedShape.collision.offset == physicsShape.collision.offset,
              "physics shape offset round-trip");
    }

    sf::Image indexedImage({2u, 1u}, sf::Color::Black);
    indexedImage.setPixel({0u, 0u}, sf::Color(7, 7, 7, 255));
    indexedImage.setPixel({1u, 0u}, sf::Color(7, 7, 7, 0));
    check(decodedPalette.applyToImage(indexedImage, &error), "CPU palette application");
    check(indexedImage.getPixel({0u, 0u}) == sf::Color(240, 20, 60, 255),
          "indexed pixel remap");
    check(indexedImage.getPixel({1u, 0u}).a == 0, "transparent pixel stays transparent");
    PaletteAsset sourcePalette;
    sourcePalette.colors = {sf::Color::Yellow, sf::Color::Magenta, sf::Color::Cyan};
    sourcePalette.sourceColors = {sf::Color::Red, sf::Color::Green, sf::Color::Blue};
    PaletteAsset decodedSourcePalette;
    check(decodedSourcePalette.fromJson(sourcePalette.toJson(), &error),
          "source color palette JSON round-trip");
    check(decodedSourcePalette.sourceColors == sourcePalette.sourceColors,
          "source color palette entries");
    sf::Image sourceColorImage({2u, 1u}, sf::Color::Red);
    sourceColorImage.setPixel({1u, 0u}, sf::Color::White);
    check(decodedSourcePalette.applyToImage(sourceColorImage, &error),
          "source color palette application");
    check(sourceColorImage.getPixel({0u, 0u}) == sf::Color::Yellow,
          "source color maps to its replacement entry");
    check(sourceColorImage.getPixel({1u, 0u}) == sf::Color::White,
          "unmapped source color remains unchanged");

    const auto tempDir = std::filesystem::temp_directory_path();
    const auto palettePath = tempDir / "wintools-palette-test.json";
    const auto animationPath = tempDir / "wintools-animation-test.json";
    const auto projectPath = tempDir / "wintools-project-test.wtproject.json";
    const auto entityPath = tempDir / "wintools-entity-test.wtentity.json";
    check(palette.save(palettePath, &error), "save palette file");
    check(animation.save(animationPath, &error), "save animation file");
    check(project.save(projectPath, &error), "save animation project");
    check(entity.save(entityPath, &error), "save entity document");
    PaletteAsset loadedPalette;
    AnimationDocument loadedAnimation;
    AnimationProject loadedProject;
    EntityDocument loadedEntity;
    check(loadedPalette.load(palettePath, &error), "load palette file");
    check(loadedAnimation.load(animationPath, &error), "load animation file");
    check(loadedProject.load(projectPath, &error), "load animation project");
    check(loadedEntity.load(entityPath, &error), "load entity document");
    check(loadedPalette.colors[7] == palette.colors[7], "saved palette color");
    check(loadedAnimation.frames[0].shapes.size() == 1, "saved frame shapes");
    check(loadedProject.clips.size() == 2, "saved project clip count");
    check(loadedProject.palettes[0].name == palette.name, "saved project palette name");
    check(loadedEntity.animationProject == entity.animationProject,
          "saved entity project reference");
    std::filesystem::remove(palettePath);
    std::filesystem::remove(animationPath);
    std::filesystem::remove(projectPath);
    std::filesystem::remove(entityPath);

    const auto exportDir = tempDir / ("wintools-frames-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(std::filesystem::create_directory(exportDir), "create frame export test directory");
    sf::Image spritesheet({4u, 2u}, sf::Color::Transparent);
    spritesheet.setPixel({0u, 0u}, sf::Color::Red);
    spritesheet.setPixel({1u, 0u}, sf::Color::Green);
    spritesheet.setPixel({2u, 0u}, sf::Color::Blue);
    spritesheet.setPixel({3u, 0u}, sf::Color::Yellow);
    const std::vector<sf::IntRect> frameRects = {
        sf::IntRect({0, 0}, {2, 2}),
        sf::IntRect({2, 0}, {2, 2})
    };
    std::vector<std::filesystem::path> exportedFrames;
    check(wintools::exportFramesAsPng(
              spritesheet, frameRects, exportDir / "walk.png", &exportedFrames, &error),
          "export cut frames as PNG");
    check(exportedFrames.size() == 2, "frame exporter output count");
    check(exportedFrames[0].filename() == "walk_000.png", "first exported frame name");
    sf::Image firstExport;
    sf::Image secondExport;
    check(firstExport.loadFromFile(exportedFrames[0]), "load first exported PNG");
    check(secondExport.loadFromFile(exportedFrames[1]), "load second exported PNG");
    check(firstExport.getSize() == sf::Vector2u(2u, 2u), "first PNG dimensions");
    check(firstExport.getPixel({0u, 0u}) == sf::Color::Red, "first PNG pixels");
    check(secondExport.getPixel({0u, 0u}) == sf::Color::Blue, "second PNG pixels");
    check(!wintools::exportFramesAsPng(
              spritesheet, frameRects, exportDir / "walk.png", nullptr, &error),
          "frame exporter refuses to overwrite existing PNGs");
    for (const auto& exportedPath : exportedFrames) {
        std::filesystem::remove(exportedPath);
    }
    std::filesystem::remove(exportDir);

    std::cout << "WinTools vertical-slice tests passed\n";
    return 0;
}
