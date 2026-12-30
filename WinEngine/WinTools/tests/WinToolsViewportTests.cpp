// Tests sans interaction : viewport Tiled, aperçu automatique, onion skin, assemblage RoomMaps.
#include "../editors/AnimEditor.hpp"
#include "../editors/FightingCharacterWorkspace.hpp"
#include "../editors/TiledMapWorkspace.hpp"
#include "../editors/WinToolsHistory.hpp"
#include "../editors/WinToolsNavigation.hpp"
#include "../editors/WinToolsViewportGrid.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

using namespace win::tools;

namespace {

int g_failures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            std::fprintf(stderr, "ECHEC ligne %d : %s\n", __LINE__, #condition);\
            ++g_failures;                                                       \
        }                                                                       \
    } while (false)

bool approxEqual(sf::Vector2f a, sf::Vector2f b) {
    return std::abs(a.x - b.x) < 0.01f && std::abs(a.y - b.y) < 0.01f;
}

void testViewport() {
    TiledMapViewport view;
    view.configure({{400.f, 50.f}, {800.f, 600.f}}, {640.f, 384.f});
    view.fitToMap();
    CHECK(approxEqual(view.worldToScreen({320.f, 192.f}), {800.f, 350.f}));

    // La fenêtre change de taille : la carte reste centrée (ancien bug « en bas à droite »).
    view.configure({{400.f, 50.f}, {1400.f, 900.f}}, {640.f, 384.f});
    CHECK(approxEqual(view.worldToScreen({320.f, 192.f}), {1100.f, 500.f}));

    const sf::Vector2f cursor{600.f, 200.f};
    const sf::Vector2f anchor = view.screenToWorld(cursor);
    view.zoomAt(cursor, 1.5f);
    CHECK(approxEqual(view.screenToWorld(cursor), anchor));

    const sf::Vector2f before = view.worldToScreen({0.f, 0.f});
    view.panBy({30.f, -20.f});
    CHECK(approxEqual(view.worldToScreen({0.f, 0.f}), before + sf::Vector2f{30.f, -20.f}));

    view.reset();
    CHECK(approxEqual(view.worldToScreen({0.f, 0.f}), {1100.f, 500.f}));
}

void testAutoPreview() {
    detail::AutoPreview preview;
    CHECK(!preview.observe("a", 0.0));
    CHECK(preview.pending());
    CHECK(!preview.observe("a", 0.10));
    CHECK(preview.observe("a", 0.20));
    CHECK(!preview.observe("a", 1.00));   // inchangé : pas de recalcul
    CHECK(!preview.observe("b", 1.00));
    CHECK(!preview.observe("c", 1.10));   // le délai repart à chaque changement
    CHECK(!preview.observe("c", 1.20));
    CHECK(preview.observe("c", 1.30));
    preview.markDone("d");
    CHECK(!preview.pending());
    CHECK(!preview.observe("d", 5.0));
}

void testOnionSkin() {
    CHECK(detail::onionSkinFrames(0, 1, 2, 2, true).empty());
    CHECK(detail::onionSkinFrames(0, 6, 0, 0, true).empty());

    const auto middle = detail::onionSkinFrames(2, 6, 1, 1, false);
    CHECK(middle.size() == 2);
    for (const auto& frame : middle) CHECK(frame.index == 2 + frame.offset);

    CHECK(detail::onionSkinFrames(0, 6, 2, 0, false).empty());
    const auto looped = detail::onionSkinFrames(0, 6, 2, 0, true);
    CHECK(looped.size() == 2);
    CHECK(looped.front().index == 4);   // la plus lointaine est dessinée en premier
    CHECK(looped.back().index == 5);

    // Aucun doublon quand le clip est plus court que la fenêtre demandée.
    CHECK(detail::onionSkinFrames(1, 3, 5, 5, true).size() == 2);
}

void writeRoom(const std::filesystem::path& path, const char* doors) {
    // 16 x 10 tuiles de 32 px, portes de 4 tuiles.
    std::ofstream out(path);
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
           "<map version=\"1.10\" orientation=\"orthogonal\" renderorder=\"right-down\" "
           "width=\"16\" height=\"10\" tilewidth=\"32\" tileheight=\"32\" infinite=\"0\">\n"
           "<tileset firstgid=\"1\" name=\"t\" tilewidth=\"32\" tileheight=\"32\" tilecount=\"2\" "
           "columns=\"2\"><image source=\"tiles.png\" width=\"64\" height=\"32\"/></tileset>\n"
           "<layer id=\"1\" name=\"sol\" width=\"16\" height=\"10\"><data encoding=\"csv\">\n";
    for (int i = 0; i < 160; ++i) out << (i ? ",1" : "1");
    out << "\n</data></layer>\n<objectgroup id=\"2\" name=\"connecteurs\">" << doors
        << "</objectgroup>\n</map>\n";
}

std::string door(int id, const char* dir, int x, int y, int w, int h) {
    return "<object id=\"" + std::to_string(id) + "\" x=\"" + std::to_string(x) + "\" y=\"" +
           std::to_string(y) + "\" width=\"" + std::to_string(w) + "\" height=\"" +
           std::to_string(h) + "\"><properties><property name=\"dir\" value=\"" + dir +
           "\"/></properties></object>";
}

void testAssembly() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "wintools_assembly_test";
    fs::create_directories(folder);
    sf::Image tiles({64u, 32u}, sf::Color(80, 80, 80));
    CHECK(tiles.saveToFile(folder / "tiles.png"));
    const std::string doors = door(1, "E", 480, 96, 32, 128) + door(2, "W", 0, 96, 32, 128);
    writeRoom(folder / "salle.tmx", doors.c_str());
    writeRoom(folder / "sans_porte.tmx", "");

    RoomAssembly assembly;
    std::string error;
    CHECK(!assembly.generate(&error));
    CHECK(!error.empty());
    CHECK(!assembly.addTemplate(folder / "absent.tmx", &error));
    CHECK(assembly.addTemplate(folder / "salle.tmx", &error));
    CHECK(!assembly.addTemplate(folder / "salle.tmx", &error));   // pas de doublon
    CHECK(assembly.templates().size() == 1);
    CHECK(assembly.templates().front().connectors.size() == 2);

    assembly.settings.roomCount = 4;
    CHECK(assembly.generate(&error));
    CHECK(assembly.hasResult());
    CHECK(assembly.layout().rooms.size() == 4);
    // Portes E/O seulement : quatre salles alignées, bord à bord.
    CHECK(std::abs(assembly.bounds().size.x - 4 * 512.f) < 0.5f);
    CHECK(std::abs(assembly.bounds().size.y - 320.f) < 0.5f);

    // Le modèle à 4 portes serait favorisé : les deux modèles doivent apparaître, à parts égales.
    const std::string cross = doors + door(3, "N", 192, 0, 128, 32) + door(4, "S", 192, 288, 128, 32);
    writeRoom(folder / "croix.tmx", cross.c_str());
    CHECK(assembly.addTemplate(folder / "croix.tmx", &error));
    assembly.settings.roomCount = 8;
    CHECK(assembly.generate(&error));
    const auto placed = assembly.usage();
    CHECK(placed.size() == 2 && placed[0] == 4 && placed[1] == 4);
    CHECK(assembly.unusedReasons().empty());

    // Portes d'une autre largeur : le modèle reste inutilisé, avec l'explication.
    const std::string narrow = door(1, "E", 480, 128, 32, 64) + door(2, "W", 0, 128, 32, 64);
    writeRoom(folder / "etroite.tmx", narrow.c_str());
    CHECK(assembly.addTemplate(folder / "etroite.tmx", &error));
    CHECK(assembly.generate(&error));
    CHECK(assembly.usage().back() == 0);
    CHECK(assembly.unusedReasons().size() == 1);

    // Édition manuelle : ajout, déplacement, aimantation porte, rotation, duplication, ordre Z, sauvegarde/chargement et suppression.
    assembly.clearTemplates();
    CHECK(assembly.addTemplate(folder / "salle.tmx", &error));
    const int r0 = assembly.addManualRoom(0, {0.f, 0.f}, &error);
    const int r1 = assembly.addManualRoom(0, {530.f, 10.f}, &error);
    CHECK(r0 == 0 && r1 == 1);
    CHECK(assembly.layout().rooms.size() == 2);
    CHECK(assembly.snapRoomToNearestDoor(1, 64.f));
    CHECK(std::abs(assembly.layout().rooms[1].position.x - 512.f) < 0.5f);
    CHECK(std::abs(assembly.layout().rooms[1].position.y - 0.f) < 0.5f);
    assembly.recomputeLinks(4.f);
    CHECK(assembly.rebuildRooms(&error));
    CHECK(assembly.hasResult());
    assembly.moveRoom(1, {1024.f, 64.f});
    CHECK(std::abs(assembly.layout().rooms[1].position.x - 1024.f) < 0.5f);
    CHECK(assembly.rotateRoom(1, 90, &error));
    CHECK(assembly.layout().rooms[1].rotation == 90);
    CHECK(assembly.roomAt({100.f, 100.f}) == 0);
    const int dup = assembly.duplicateRoom(0, &error);
    CHECK(dup == 2 && assembly.layout().rooms.size() == 3);
    CHECK(assembly.moveRoomLayer(2, -1) == 1);
    const fs::path layoutPath = folder / "test.wtlayout.json";
    CHECK(assembly.saveLayout(layoutPath, &error));
    RoomAssembly reloaded;
    CHECK(reloaded.loadLayout(layoutPath, &error));
    CHECK(reloaded.layout().rooms.size() == 3);
    CHECK(assembly.placeAllTemplatesSideBySide(32.f, &error) == 1);
    CHECK(assembly.layout().rooms.size() == 4);
    assembly.removeRoom(0);
    CHECK(assembly.layout().rooms.size() == 3);
    assembly.clearRooms();
    CHECK(!assembly.hasResult());

    assembly.clearTemplates();
    CHECK(!assembly.hasResult());
    CHECK(assembly.templates().empty());

    std::error_code ignored;
    fs::remove_all(folder, ignored);
}

void testLabeledHistory() {
    LabeledHistory<int> history;
    CHECK(!history.canUndo() && !history.canRedo());
    history.push(1, "Un");
    history.push(2, "Deux");
    history.push(3, "Trois");
    CHECK(history.canUndo() && !history.canRedo());
    CHECK(history.undoEntries().size() == 3);
    int out = 0;
    CHECK(history.undo(4, out) && out == 3);
    CHECK(history.canRedo() && history.redoEntries().size() == 1);
    CHECK(history.jumpToUndo(0, out, out) && out == 1);
    CHECK(history.redoEntries().size() == 3);
    CHECK(history.jumpToRedo(2, out, out) && out == 4);
    history.clear();
    CHECK(!history.canUndo() && !history.canRedo());
}

void testEditingHelpers() {
    const sf::FloatRect box{{10.f, 20.f}, {40.f, 30.f}};
    const auto topLeft = detail::resizeRectByCorner(box, 0, {-5.f, -5.f});
    CHECK(approxEqual(topLeft.position, {5.f, 15.f}) && approxEqual(topLeft.size, {45.f, 35.f}));
    const auto bottomRight = detail::resizeRectByCorner(box, 2, {-500.f, -500.f});
    CHECK(approxEqual(bottomRight.position, {10.f, 20.f}) && approxEqual(bottomRight.size, {4.f, 4.f}));
    const auto snapped = detail::resizeRectByCorner({{0.f, 0.f}, {32.f, 32.f}}, 2, {11.f, -7.f}, 16.f);
    CHECK(approxEqual(snapped.size, {48.f, 32.f}));

    CHECK(std::abs(snapFloatToGrid(19.f, true, 16.f) - 16.f) < 0.01f);
    CHECK(std::abs(snapFloatToGrid(19.f, false, 16.f) - 19.f) < 0.01f);
    CHECK(approxEqual(snapVectorToGrid({13.f, -21.f}, true, 8.f), {16.f, -24.f}));

    win::AnimClip clip;
    win::AnimFrame tall; tall.w = 40; tall.h = 80;
    win::AnimFrame wide; wide.w = 96; wide.h = 64;
    clip.frames = {tall, wide};
    CHECK(approxEqual(detail::clipFrameExtent(clip), {96.f, 80.f}));

    win::AnimFrame frame; frame.x = 100; frame.y = 0; frame.w = 40; frame.h = 80;
    frame.pivotX = 0.5f; frame.pivotY = 1.f;
    const auto pixel = detail::spritePixelAt({-20.f, -80.f}, frame);
    CHECK(pixel && pixel->x == 100u && pixel->y == 0u);
    CHECK(!detail::spritePixelAt({20.f, -1.f}, frame));

    std::vector<win::AnimFrame> previous{tall};
    previous[0].boxes.push_back({win::AnimBoxType::Hit, 1, 2, 3, 4});
    std::vector<win::AnimFrame> recut{tall, wide};
    detail::keepFrameData(recut, previous);
    CHECK(recut[0].boxes.size() == 1 && recut[1].boxes.empty());

    CHECK(classifyDroppedFile("a/Hero.PNG") == DroppedFileKind::Image);
    CHECK(classifyDroppedFile("salle.tmx") == DroppedFileKind::TiledMap);
    CHECK(classifyDroppedFile("x.anim.json") == DroppedFileKind::Animation);
    CHECK(classifyDroppedFile("x.fighter.json") == DroppedFileKind::Fighter);
    CHECK(classifyDroppedFile("x.wtentity.json") == DroppedFileKind::Entity);
    CHECK(classifyDroppedFile("x.wtdata.json") == DroppedFileKind::DataStudio);
    CHECK(classifyDroppedFile("x.ogg") == DroppedFileKind::Audio);
    CHECK(classifyDroppedFile("x.json") == DroppedFileKind::Unknown);
}

// Des images ajoutées à une planche doivent survivre à l'enregistrement puis à la réouverture.
void testSaveAfterAddingImages() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "wintools_compose_test";
    fs::create_directories(folder);
    CHECK(sf::Image({64u, 32u}, sf::Color::Red).saveToFile(folder / "planche.png"));
    CHECK(sf::Image({16u, 48u}, sf::Color::Blue).saveToFile(folder / "extra.png"));

    AnimEditor editor;
    std::string error;
    CHECK(editor.loadSpriteSheet(folder / "planche.png", &error));
    CHECK(editor.appendImagesAsFrames({folder / "extra.png"}, &error));
    CHECK(editor.saveFileAs(folder / "clip.anim.json", &error));
    CHECK(fs::exists(folder / "clip.anim_sheet.png"));

    AnimEditor reopened;
    CHECK(reopened.loadFile(folder / "clip.anim.json", &error));
    CHECK(reopened.hasFrames());
    sf::Image saved;
    CHECK(saved.loadFromFile(folder / "clip.anim_sheet.png"));
    CHECK(saved.getSize().x >= 64u + 16u && saved.getSize().y >= 48u);

    std::error_code ignored;
    fs::remove_all(folder, ignored);
}

} // namespace

int main() {
    testEditingHelpers();
    testSaveAfterAddingImages();
    testViewport();
    testAutoPreview();
    testOnionSkin();
    testAssembly();
    testLabeledHistory();
    if (g_failures == 0) std::puts("WinToolsViewportTests : OK");
    return g_failures == 0 ? 0 : 1;
}
