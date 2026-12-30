#include "../qt/AnimationDocumentModel.hpp"
#include "../qt/AudioPreview.hpp"
#include "../qt/WinToolsMainWindow.hpp"
#include "../qt/WaveformWidget.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QGraphicsView>
#include <QGraphicsPolygonItem>
#include <QGraphicsScene>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QSlider>
#include <QTemporaryDir>
#include <QTimer>
#include <QTableWidget>
#include <SFML/Audio/SoundBuffer.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void testHomeNavigation() {
    win::tools::qt::WinToolsMainWindow window;
    check(window.currentPageName() == "home", "the app should open on Home");
    window.show();
    QApplication::processEvents();
    check(window.currentPageName() == "home",
          "the Home page should remain selected after the window is shown");
    auto* stack = window.findChild<QStackedWidget*>("workspaceStack");
    check(stack != nullptr, "the workspace stack should exist");
    QWidget* homePage = stack->widget(0);
    QWidget* central = window.centralWidget();
    for (const QSize size : {QSize(800, 500), QSize(960, 640), QSize(1280, 800)}) {
        window.resize(size);
        QApplication::processEvents();
        const QRect centralRect(central->mapTo(&window, QPoint(0, 0)), central->size());
        check(window.rect().contains(centralRect),
              "the central content should fit inside the main window");
        const QRect stackRect(stack->mapTo(central, QPoint(0, 0)), stack->size());
        check(central->rect().contains(stackRect),
              "the workspace stack should fit inside the window content area");
        const QRect pageRect(homePage->mapTo(stack, QPoint(0, 0)), homePage->size());
        check(stack->rect().contains(pageRect),
              "the Home page should fit inside the workspace at supported window sizes");
        for (const char* name : {"newAnimationButton", "idlePresetButton",
                                 "openAnimationButton", "openLevelButton",
                                 "openAudioButton", "entityWorkspaceButton",
                                 "homeTitle", "homeDescription"}) {
            auto* widget = homePage->findChild<QWidget*>(name);
            check(widget != nullptr, "all Home content should be present");
            const QRect contentRect(widget->mapTo(stack, QPoint(0, 0)), widget->size());
            check(stack->rect().contains(contentRect),
                  "Home content should remain visible inside the workspace");
            const QRect windowContentRect(widget->mapTo(&window, QPoint(0, 0)), widget->size());
            check(window.rect().contains(windowContentRect),
                  "Home content should remain visible inside the main window");
            if (std::string(name) == "homeDescription") {
                check(widget->width() <= 560,
                      "Home description should wrap within a readable maximum width");
            }
        }
    }
    const auto clickNavigationButton = [&](const char* objectName,
                                           const char* pageName,
                                           const char* failure) {
        auto* button = window.findChild<QPushButton*>(objectName);
        check(button != nullptr, "workspace navigation buttons should exist");
        button->click();
        QApplication::processEvents();
        check(window.currentPageName() == pageName, failure);
    };
    clickNavigationButton("animationNavButton", "animation",
                          "Animation navigation should work from its button");
    auto* animationPage = stack->widget(1);
    auto* idlePresetButton = animationPage->findChild<QPushButton*>("idlePresetButton");
    check(idlePresetButton != nullptr, "Animation should expose the bundled preset");
    idlePresetButton->click();
    QApplication::processEvents();
    auto* frameName = window.findChild<QLineEdit*>("frameNameEdit");
    check(frameName != nullptr, "Animation should expose frame name properties");
    frameName->setText("Walk contact");
    check(QMetaObject::invokeMethod(frameName, "editingFinished",
                                    Qt::DirectConnection),
          "the frame name editor should expose its completion signal");
    check(window.animationModel().document().frames.front().name == "Walk contact",
          "editing a frame name should update the animation document");
    auto* pivotX = window.findChild<QDoubleSpinBox*>("framePivotXSpinBox");
    check(pivotX != nullptr, "Animation should expose frame pivot properties");
    pivotX->setValue(0.35);
    check(QMetaObject::invokeMethod(pivotX, "editingFinished",
                                    Qt::DirectConnection),
          "the pivot editor should expose its completion signal");
    check(std::abs(window.animationModel().document().frames.front().pivot.x -
                   0.35f) < 0.001f,
          "editing the pivot should update the animation document");
    auto* frameX = window.findChild<QSpinBox*>("frameXSpinBox");
    check(frameX != nullptr, "Animation should expose frame source coordinates");
    frameX->setValue(4);
    check(QMetaObject::invokeMethod(frameX, "editingFinished",
                                    Qt::DirectConnection),
          "the source rectangle editor should expose its completion signal");
    check(window.animationModel().document().frames.front().rect.position.x == 4,
          "editing the source rectangle should update the animation document");
    clickNavigationButton("levelNavButton", "level",
                          "Entity/Level navigation should work from its button");
    clickNavigationButton("audioNavButton", "audio",
                          "Audio navigation should work from its button");
    clickNavigationButton("fightingCharacterNavButton", "fighter",
                          "FightingCharacter navigation should work from its button");
    auto* addMove = window.findChild<QPushButton*>("addFighterMoveButton");
    check(addMove != nullptr, "FightingCharacter should expose move creation");
    addMove->click();
    check(window.fightingCharacterModel().character().moves.size() == 1,
          "creating a move in Qt should update the engine character document");
    auto* addHitbox = window.findChild<QPushButton*>("addFighterHitboxButton");
    check(addHitbox != nullptr, "FightingCharacter should expose hitbox creation");
    addHitbox->click();
    const auto& fighter = window.fightingCharacterModel().character();
    check(!fighter.moves.empty() && fighter.moves.begin()->second.hitboxes.size() == 1,
          "adding a hitbox in Qt should update the selected engine move");
    auto* fighterTimeline = window.findChild<QSlider*>("fighterFrameSlider");
    auto* fighterPreview = window.findChild<QGraphicsScene*>("fighterColliderPreviewScene");
    check(fighterTimeline && fighterTimeline->maximum() == 30 && fighterPreview,
          "FightingCharacter should expose a move-frame timeline and live collider preview");
    fighterTimeline->setValue(0);
    check(fighterPreview->items().size() == 2,
          "inactive-frame hitboxes should be hidden from the move preview");
    fighterTimeline->setValue(4);
    check(fighterPreview->items().size() > 2,
          "moving the timeline to an active frame should reveal its hitbox");
    auto* fighterJson = window.findChild<QPlainTextEdit*>("fighterAdvancedJsonEdit");
    auto* applyFighterJson =
        window.findChild<QPushButton*>("applyFighterAdvancedJsonButton");
    check(fighterJson && applyFighterJson,
          "the complete CharacterData model should have an advanced editor");
    auto fullCharacter = window.fightingCharacterModel().character().toJson();
    fullCharacter["customData"]["qt_test"] = "preserved";
    fighterJson->setPlainText(QString::fromStdString(fullCharacter.dump(2)));
    applyFighterJson->click();
    check(window.fightingCharacterModel().character().customData.at("qt_test") ==
              "preserved",
          "advanced JSON should edit engine fields not present in the basic inspector");
    clickNavigationButton("homeNavButton", "home",
                          "Home should remain reachable from its button");
    window.close();
}

void testFightingCharacterDocumentLifecycle() {
    QTemporaryDir directory;
    check(directory.isValid(), "temporary character directory should be available");
    win::tools::qt::FightingCharacterDocumentModel model;
    model.createEmpty();
    check(model.setIdentity("hero", "hero_internal", "Hero", "WinTools",
                            "Sample fighter", "sprites/hero.png") &&
              model.setStats(1250, 4.f, 13.f, 0.9f),
          "character identity and engine stats should be editable");
    const auto moveId = model.addMove();
    auto move = model.character().moves.at(moveId);
    move.name = "Heavy";
    move.displayName = "Heavy";
    move.startSound = "swing";
    move.hitEffect = "impact";
    check(model.setMove(moveId, move),
          "move properties and linked animation/audio/VFX fields should be editable");
    check(model.addCollider(moveId, win::Fighting::HitboxType::Hitbox),
          "the move should accept a hitbox");
    auto collider = model.character().moves.at(moveId).hitboxes.front();
    collider.bounds = {{28.f, -52.f}, {32.f, 20.f}};
    collider.damage = 175;
    collider.startFrame = 5;
    collider.endFrame = 8;
    check(model.setCollider(moveId, win::Fighting::HitboxType::Hitbox, 0, collider),
          "hitbox geometry, damage, and active frames should be editable");
    std::string error;
    auto completeCharacter = model.character().toJson();
    completeCharacter["customData"]["authoring_tag"] = "designer";
    check(model.replaceFromJson(completeCharacter, &error) &&
              model.character().customData.at("authoring_tag") == "designer",
          "advanced CharacterData JSON should validate and replace the complete engine model");
    const auto path = std::filesystem::path(directory.path().toStdString()) /
                      "hero.character.json";
    check(model.saveAs(path, &error) && !model.isDirty(),
          "the FightingCharacter document should save through the engine serializer");
    win::tools::qt::FightingCharacterDocumentModel reopened;
    check(reopened.open(path, &error), "saved FightingCharacter should reopen");
    const auto& character = reopened.character();
    const auto& savedMove = character.moves.at(moveId);
    check(character.id == "hero" && character.stats.health == 1250 &&
              std::abs(character.stats.walkSpeed - 4.f) < 0.001f &&
              savedMove.startSound == "swing" && savedMove.hitEffect == "impact" &&
              savedMove.hitboxes.size() == 1 &&
              savedMove.hitboxes.front().bounds.position.x == 28.f &&
              savedMove.hitboxes.front().damage == 175 &&
              savedMove.hitboxes.front().startFrame == 5,
          "saved character identity, stats, move links, and hitbox data should persist");
}

void testAnimationLifecycleAndFrameDeletion() {
    QTemporaryDir directory;
    check(directory.isValid(), "temporary test directory should be available");

    win::tools::qt::AnimationDocumentModel model;
    model.createEmpty();
    check(model.document().frames.empty() && model.isDirty(),
          "new animation should be empty and marked dirty");
    check(model.createIdlePreset(), "bundled Idle preset should load");
    check(model.document().clipName == "Idle" && model.document().frames.size() == 4,
          "Idle preset should contain a four-frame animation");
    model.setSelectedFrame(1);
    check(model.removeFrame(1) && model.selectedFrame() == 1 &&
              model.document().frames.size() == 3,
          "deleting a selected frame should select the next frame and keep indices valid");
    check(model.removeFrame(2) && model.selectedFrame() == 1,
          "deleting the last frame should select the new last frame");
    check(model.addFrameFromSheet(model.resolveSpriteSheet()) &&
              model.document().frames.size() == 3 &&
              model.selectedFrame() == 2,
          "adding a frame should duplicate the selected frame");
    check(model.setFrameName(2, "Run contact") &&
              model.setFrameRect(2, sf::IntRect({5, 1}, {12, 14})) &&
              model.setFramePivot(2, {0.25f, 0.75f}),
          "frame property edits should update the selected document data");
    check(!model.setFrameRect(2, sf::IntRect({63, 0}, {2, 2})) &&
              !model.setFramePivot(2, {std::numeric_limits<float>::quiet_NaN(), 0.f}),
          "frame property editors should reject out-of-sheet rectangles and non-finite pivots");

    const auto savePath = std::filesystem::path(directory.path().toStdString()) /
                          "idle-copy.anim.json";
    std::string error;
    check(model.saveAs(savePath, &error) && !model.isDirty(),
          "Save As should persist the animation document");
    win::tools::qt::AnimationDocumentModel reopened;
    check(reopened.open(savePath, &error) && reopened.document().frames.size() == 3 &&
              reopened.document().clipName == "Idle" &&
              reopened.document().frames[2].name == "Run contact" &&
              reopened.document().frames[2].rect.position == sf::Vector2i(5, 1) &&
              reopened.document().frames[2].rect.size == sf::Vector2i(12, 14) &&
              std::abs(reopened.document().frames[2].pivot.x - 0.25f) < 0.001f &&
              std::filesystem::exists(reopened.resolveSpriteSheet()),
          "opening a saved animation should restore frame properties and resolve its spritesheet");
}

void testAnimationCutterTimelineAndHistory() {
    win::tools::qt::AnimationDocumentModel model;
    std::string error;
    check(model.createIdlePreset(&error),
          "the bundled Idle animation should provide a cutter source");
    win::SpriteSheetCutterConfig config;
    config.frameWidth = 16;
    config.frameHeight = 16;
    config.cols = 4;
    config.rows = 1;
    config.mode = win::SpriteSheetCutterConfig::CutMode::Grid;
    check(model.cutSpritesheet(config, 0.1f, &error) &&
              model.document().frames.size() == 4 &&
              model.document().frames[3].rect.position.x == 48 &&
              std::abs(model.document().frames[0].duration - 0.1f) < 0.001f,
          "the Qt model should use WinEngine's cutter to create actual animation frames");
    check(model.undo() && model.document().frames.size() == 4 &&
              std::abs(model.document().frames[0].duration - 0.12f) < 0.001f &&
              model.redo() &&
              std::abs(model.document().frames[0].duration - 0.1f) < 0.001f,
          "animation model undo and redo should restore complete document state");

    QTemporaryDir directory;
    check(directory.isValid(), "temporary animation directory should be available");
    const auto path = std::filesystem::path(directory.path().toStdString()) /
                      "cut.anim.json";
    check(model.saveAs(path, &error), "cut animation should save after redo");
    win::tools::qt::AnimationDocumentModel reopened;
    check(reopened.open(path, &error) &&
              reopened.document().frames.size() == 4 &&
              reopened.document().cutterConfig.frameWidth == 16 &&
              reopened.document().cutterConfig.cols == 4,
          "cut frames and cutter settings should persist and reopen");

    win::tools::qt::WinToolsMainWindow window;
    window.show();
    window.findChild<QPushButton*>("animationNavButton")->click();
    window.findChild<QPushButton*>("idlePresetButton")->click();
    auto* timeline = window.findChild<QSlider*>("animationTimelineSlider");
    auto* onion = window.findChild<QCheckBox*>("onionSkinCheckBox");
    auto* play = window.findChild<QPushButton*>("playAnimationButton");
    auto* scene = window.findChild<QGraphicsScene*>("animationPreviewScene");
    check(timeline && onion && play && scene && timeline->maximum() == 3,
          "Animation should expose a frame timeline, playback, and onion-skin controls");
    timeline->setValue(2);
    check(window.animationModel().selectedFrame() == 2,
          "scrubbing the timeline should select the corresponding animation frame");
    onion->setChecked(true);
    bool hasOnion = false;
    for (auto* item : scene->items()) {
        if (item->data(0).toString() == "onion-skin") {
            hasOnion = std::abs(item->opacity() - 0.28) < 0.001;
        }
    }
    check(hasOnion,
          "enabling onion skin should draw a ghost of the preceding frame in preview");
    window.close();
}

void testEntityColliderAuthoringAndPersistence() {
    QTemporaryDir directory;
    check(directory.isValid(), "temporary entity directory should be available");
    const auto entityPath = std::filesystem::path(directory.path().toStdString()) /
                            "player.wtentity.json";

    win::tools::qt::WinToolsMainWindow window;
    window.show();
    window.findChild<QPushButton*>("entityNavButton")->click();
    QApplication::processEvents();
    check(window.currentPageName() == "entity",
          "the standalone entity authoring workspace should be reachable");
    window.findChild<QPushButton*>("newEntityButton")->click();
    auto* profileName = window.findChild<QLineEdit*>("entityProfileNameEdit");
    auto* addBox = window.findChild<QPushButton*>("addBoxColliderButton");
    auto* colliderList = window.findChild<QListWidget*>("colliderList");
    check(profileName && addBox && colliderList,
          "the entity workspace should expose name and collider authoring controls");
    profileName->setText("Player");
    check(QMetaObject::invokeMethod(profileName, "editingFinished",
                                    Qt::DirectConnection),
          "entity name editing should complete through the Qt form");
    addBox->click();
    QApplication::processEvents();
    check(colliderList->count() == 1,
          "adding a Box should create a collider in the entity model");

    auto* width = window.findChild<QDoubleSpinBox*>("colliderWidthSpinBox");
    auto* offsetX = window.findChild<QDoubleSpinBox*>("colliderOffsetXSpinBox");
    auto* semantic = window.findChild<QLineEdit*>("colliderSemanticEdit");
    auto* trigger = window.findChild<QCheckBox*>("colliderTriggerCheckBox");
    auto* scene = window.findChild<QGraphicsScene*>("entityPreviewScene");
    check(width && offsetX && semantic && trigger && scene,
          "collider inspector and preview should be present");
    width->setValue(48.0);
    check(QMetaObject::invokeMethod(width, "editingFinished", Qt::DirectConnection),
          "collider dimension editing should complete through the Qt form");
    offsetX->setValue(12.0);
    check(QMetaObject::invokeMethod(offsetX, "editingFinished", Qt::DirectConnection),
          "collider offset editing should complete through the Qt form");
    semantic->setText("hurtbox");
    check(QMetaObject::invokeMethod(semantic, "editingFinished", Qt::DirectConnection),
          "collider semantic editing should complete through the Qt form");
    trigger->setChecked(true);
    const auto& collider = window.entityModel().profile().colliders.front();
    check(window.entityModel().profile().name == "Player" &&
              collider.shape == win::tools::EntityColliderShape::Box &&
              collider.width == 48.f && collider.offsetX == 12.f &&
              collider.semantic == "hurtbox" && collider.isTrigger,
          "Qt property edits should update the real WinTools entity profile");
    bool previewMatchesModel = false;
    for (auto* item : scene->items()) {
        if (item->data(0).toInt() != 0) continue;
        auto* polygon = dynamic_cast<QGraphicsPolygonItem*>(item);
        if (polygon) {
            previewMatchesModel =
                std::abs(polygon->polygon().boundingRect().width() - 48.0) < 0.01;
        }
    }
    check(previewMatchesModel,
          "the collider preview should reflect its edited model dimensions");

    auto* archetype = window.findChild<QComboBox*>("entityArchetypeComboBox");
    auto* applyArchetype = window.findChild<QPushButton*>("applyEntityArchetypeButton");
    check(archetype && applyArchetype,
          "the entity profile should expose reusable runtime archetypes");
    archetype->setCurrentIndex(0);
    applyArchetype->click();
    check(window.entityModel().profile().properties.at("archetype") == "prop" &&
              window.entityModel().profile().properties.at("destructible") == "false",
          "applying an archetype should populate the existing entity profile data");

    auto* animationProject = window.findChild<QLineEdit*>("entityAnimationProjectEdit");
    auto* defaultClip = window.findChild<QLineEdit*>("entityDefaultClipEdit");
    auto* fightingCharacter = window.findChild<QLineEdit*>("entityFightingCharacterEdit");
    animationProject->setText("assets/hero.anim.json");
    defaultClip->setText("idle");
    fightingCharacter->setText("characters/hero.fighter.json");
    check(QMetaObject::invokeMethod(animationProject, "editingFinished", Qt::DirectConnection),
          "asset links should be editable from the Qt entity profile");
    auto* customProperties = window.findChild<QTableWidget*>("entityCustomPropertiesTable");
    auto* addProperty = window.findChild<QPushButton*>("addEntityPropertyButton");
    check(customProperties && addProperty, "custom entity properties should have a key/value editor");
    addProperty->click();
    int propertyRow = -1;
    for (int i = 0; i < customProperties->rowCount(); ++i) {
        if (customProperties->item(i, 0)->text() == "property_1") propertyRow = i;
    }
    check(propertyRow >= 0, "adding a custom property should create a real profile key");
    customProperties->item(propertyRow, 1)->setText("boss");
    auto* sounds = window.findChild<QTableWidget*>("entitySoundsTable");
    auto* effects = window.findChild<QTableWidget*>("entityEffectsTable");
    window.findChild<QPushButton*>("addEntitySoundButton")->click();
    window.findChild<QPushButton*>("addEntityEffectButton")->click();
    sounds->item(0, 1)->setText("audio/hit.wav");
    effects->item(0, 1)->setText("vfx/impact.json");
    check(window.entityModel().profile().animationProject == "assets/hero.anim.json" &&
              window.entityModel().profile().defaultClip == "idle" &&
              window.entityModel().profile().fightingCharacter ==
                  "characters/hero.fighter.json" &&
              window.entityModel().profile().properties.at("property_1") == "boss" &&
              window.entityModel().profile().sounds.at("sound_1") == "audio/hit.wav" &&
              window.entityModel().profile().effects.at("effect_1") == "vfx/impact.json",
          "animation, fighter, custom property, sound, and VFX links should mutate the profile");

    window.findChild<QComboBox*>("advancedColliderShapeComboBox")->setCurrentIndex(0);
    window.findChild<QPushButton*>("addAdvancedColliderButton")->click();
    auto* vertices = window.findChild<QTableWidget*>("colliderVerticesTable");
    check(vertices && vertices->rowCount() == 3,
          "adding a polygon collider should create editable local vertices");
    vertices->item(0, 0)->setText("-24");
    check(std::abs(window.entityModel().profile().colliders.back().points.front()[0] + 24.f) <
              0.001f,
          "editing a polygon vertex should update the authored collider geometry");
    bool hasVertexHandles = false;
    for (auto* item : scene->items()) {
        if (dynamic_cast<QGraphicsEllipseItem*>(item) &&
            item->data(1).isValid()) hasVertexHandles = true;
    }
    check(hasVertexHandles,
          "selected polygon colliders should expose draggable vertex handles in the preview");
    const int selectedColliderIndex =
        window.findChild<QListWidget*>("colliderList")->currentRow();
    QGraphicsEllipseItem* firstVertexHandle = nullptr;
    for (auto* item : scene->items()) {
        auto* handle = dynamic_cast<QGraphicsEllipseItem*>(item);
        if (handle && handle->data(0).toInt() == selectedColliderIndex &&
            handle->data(1).toInt() == 0) {
            firstVertexHandle = handle;
            break;
        }
    }
    const auto sceneViews = scene->views();
    check(firstVertexHandle && !sceneViews.empty(),
          "the selected collider should expose a vertex handle in a live Qt view");
    const auto beforeDrag =
        window.entityModel().profile().colliders[static_cast<std::size_t>(
            selectedColliderIndex)].points.front();
    auto* viewport = sceneViews.front()->viewport();
    const QPoint start = sceneViews.front()->mapFromScene(
        firstVertexHandle->mapToScene(firstVertexHandle->rect().center()));
    const QPoint finish = start + QPoint(14, 9);
    check(viewport->rect().contains(start) && viewport->rect().contains(finish),
          "the polygon vertex handle should be visible inside the preview viewport");
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(start),
                      QPointF(viewport->mapToGlobal(start)), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &press);
    QMouseEvent move(QEvent::MouseMove, QPointF(finish),
                     QPointF(viewport->mapToGlobal(finish)), Qt::NoButton,
                     Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &move);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(finish),
                        QPointF(viewport->mapToGlobal(finish)), Qt::LeftButton,
                        Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(viewport, &release);
    QApplication::processEvents();
    const auto afterDrag =
        window.entityModel().profile().colliders[static_cast<std::size_t>(
            selectedColliderIndex)].points.front();
    check(std::abs(afterDrag[0] - beforeDrag[0]) > 1.f ||
              std::abs(afterDrag[1] - beforeDrag[1]) > 1.f,
          "dragging the vertex handle should change the authored collider point");

    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(entityPath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    window.findChild<QPushButton*>("saveAsEntityButton")->click();
    QApplication::processEvents();
    check(std::filesystem::exists(entityPath) && !window.entityModel().isDirty(),
          "Save As should persist the entity profile from the Qt workspace");
    window.findChild<QPushButton*>("newEntityButton")->click();
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(entityPath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    window.findChild<QPushButton*>("openEntityButton")->click();
    QApplication::processEvents();
    check(window.entityModel().profile().name == "Player" &&
              window.entityModel().profile().colliders.size() == 2 &&
              !window.entityModel().isDirty(),
          "the Qt open flow should restore the saved entity profile");
    win::tools::EntityProfile reopened;
    std::string error;
    check(reopened.load(entityPath, &error) && reopened.name == "Player" &&
              reopened.colliders.size() == 2 &&
              reopened.colliders.front().width == 48.f &&
              reopened.colliders.front().offsetX == 12.f &&
              reopened.colliders.front().semantic == "hurtbox" &&
              reopened.colliders.front().isTrigger &&
              reopened.animationProject == "assets/hero.anim.json" &&
              reopened.defaultClip == "idle" &&
              reopened.fightingCharacter == "characters/hero.fighter.json" &&
              reopened.properties.at("property_1") == "boss" &&
              reopened.sounds.at("sound_1") == "audio/hit.wav" &&
              reopened.effects.at("effect_1") == "vfx/impact.json" &&
              reopened.colliders.back().points.front() == afterDrag,
          "reopening should restore collider drag, asset links, sound/VFX links, and custom data");
    window.close();
}

void testAudioSeekAndReverseSemantics() {
    const std::int16_t interleaved[] = {1000, -1000, 2000, -2000, 3000, -3000};
    const auto normal = win::tools::qt::AudioPreview::convertSamples(
        interleaved, 6, 2, false);
    const auto reversed = win::tools::qt::AudioPreview::convertSamples(
        interleaved, 6, 2, true);
    check(normal.size() == 6 && normal[0] > 0.f && normal[1] < 0.f,
          "normal preview conversion should preserve interleaved channel order");
    check(reversed[0] == normal[4] && reversed[1] == normal[5] &&
              reversed[4] == normal[0] && reversed[5] == normal[1],
          "reverse preview should reverse frames without swapping stereo channels");
    check(std::abs(win::tools::qt::AudioPreview::seekTime(0.25f, 8.f) - 2.f) < 0.001f &&
              win::tools::qt::AudioPreview::seekTime(1.5f, 8.f) == 8.f &&
              win::tools::qt::AudioPreview::seekTime(-1.f, 8.f) == 0.f,
          "waveform coordinates should map to clamped AudioManager seek times");

    win::tools::qt::WaveformWidget waveform;
    waveform.resize(240, 100);
    waveform.setDuration(8.f);
    float soughtTo = -1.f;
    waveform.setSeekHandler([&](float seconds) { soughtTo = seconds; });
    QMouseEvent click(QEvent::MouseButtonPress, QPointF(120, 50),
                      QPointF(120, 50), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QApplication::sendEvent(&waveform, &click);
    check(std::abs(soughtTo - 4.f) < 0.05f,
          "clicking the waveform should invoke the seek callback at the clicked time");
}

void testAudioBankEditingAndProcessedExport() {
    QTemporaryDir directory;
    check(directory.isValid(), "temporary audio test directory should be available");
    const auto sourcePath = std::filesystem::path(directory.path().toStdString()) /
                            "tone.wav";
    const auto bankPath = std::filesystem::path(directory.path().toStdString()) /
                          "project.audiobank.json";
    const auto exportPath = std::filesystem::path(directory.path().toStdString()) /
                            "tone-processed.wav";
    const auto replacePath = std::filesystem::path(directory.path().toStdString()) /
                             "tone-replaced.wav";
    std::vector<float> samples(4410);
    for (std::size_t i = 0; i < samples.size(); ++i) {
        samples[i] = 0.4f * std::sin(2.0 * 3.141592653589793 * 440.0 *
                                     static_cast<double>(i) / 44100.0);
    }
    std::string error;
    check(win::tools::AudioConnectorWorkspace::writeWavPcm16(
              sourcePath, samples, 1, 44100, &error),
          "the test source wav should be created");

    win::tools::qt::WinToolsMainWindow window;
    window.show();
    window.findChild<QPushButton*>("audioNavButton")->click();
    auto* tabs = window.findChild<QTabWidget*>("audioTabs");
    check(tabs != nullptr, "Audio should expose its bank workspace tab");
    tabs->setCurrentIndex(1);
    window.findChild<QPushButton*>("newAudioBankButton")->click();
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(sourcePath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    window.findChild<QPushButton*>("addAudioBankEntryButton")->click();
    QApplication::processEvents();
    auto* entries = window.findChild<QListWidget*>("audioBankEntryList");
    check(entries && entries->count() == 1,
          "adding a file should create a real audio-bank entry");

    auto* trimStart = window.findChild<QDoubleSpinBox*>("audioTrimStartSpinBox");
    auto* trimEnd = window.findChild<QDoubleSpinBox*>("audioTrimEndSpinBox");
    auto* fadeIn = window.findChild<QDoubleSpinBox*>("audioFadeInSpinBox");
    auto* gain = window.findChild<QDoubleSpinBox*>("audioGainSpinBox");
    auto* pitch = window.findChild<QDoubleSpinBox*>("audioPitchSpinBox");
    auto* effect = window.findChild<QComboBox*>("audioEffectComboBox");
    auto* category = window.findChild<QComboBox*>("audioCategoryComboBox");
    auto* loop = window.findChild<QCheckBox*>("audioLoopCheckBox");
    auto* loopPoints = window.findChild<QCheckBox*>("audioLoopPointsCheckBox");
    auto* loopStart = window.findChild<QDoubleSpinBox*>("audioLoopStartSpinBox");
    auto* loopEnd = window.findChild<QDoubleSpinBox*>("audioLoopEndSpinBox");
    auto* effectMix = window.findChild<QDoubleSpinBox*>("audioEffectMixSpinBox");
    auto* reverse = window.findChild<QCheckBox*>("audioReverseCheckBox");
    auto* normalize = window.findChild<QCheckBox*>("audioNormalizeCheckBox");
    check(trimStart && trimEnd && fadeIn && gain && pitch && effect && category &&
              loop && loopPoints && loopStart && loopEnd && effectMix &&
              reverse && normalize,
          "the audio-bank inspector should expose real processing controls");
    trimStart->setValue(0.02);
    check(QMetaObject::invokeMethod(trimStart, "editingFinished", Qt::DirectConnection),
          "trim start should edit the selected bank entry");
    trimEnd->setValue(0.08);
    check(QMetaObject::invokeMethod(trimEnd, "editingFinished", Qt::DirectConnection),
          "trim end should edit the selected bank entry");
    fadeIn->setValue(0.01);
    check(QMetaObject::invokeMethod(fadeIn, "editingFinished", Qt::DirectConnection),
          "fade-in should edit the selected bank entry");
    gain->setValue(1.5);
    check(QMetaObject::invokeMethod(gain, "editingFinished", Qt::DirectConnection),
          "gain should edit the selected bank entry");
    pitch->setValue(1.25);
    check(QMetaObject::invokeMethod(pitch, "editingFinished", Qt::DirectConnection),
          "pitch should edit the selected bank entry");
    effect->setCurrentIndex(4);
    effectMix->setValue(0.35);
    check(QMetaObject::invokeMethod(effectMix, "editingFinished", Qt::DirectConnection),
          "effect mix should edit the selected bank entry");
    category->setCurrentIndex(4);
    loop->setChecked(true);
    loopPoints->setChecked(true);
    loopStart->setValue(0.01);
    loopEnd->setValue(0.09);
    check(QMetaObject::invokeMethod(loopEnd, "editingFinished", Qt::DirectConnection),
          "loop points should edit the selected bank entry");
    reverse->setChecked(true);
    normalize->setChecked(true);

    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(bankPath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    window.findChild<QPushButton*>("saveAsAudioBankButton")->click();
    QApplication::processEvents();
    check(std::filesystem::exists(bankPath),
          "Save As should persist the audio bank document");
    win::tools::AudioBankDocument reopened;
    check(reopened.load(bankPath, &error) && reopened.entries.size() == 1 &&
              reopened.entries.front().trimStart == 0.02f &&
              reopened.entries.front().trimEnd == 0.08f &&
              reopened.entries.front().fadeIn == 0.01f &&
              reopened.entries.front().gain == 1.5f &&
              reopened.entries.front().pitch == 1.25f &&
              reopened.entries.front().reverse && reopened.entries.front().normalize &&
              reopened.entries.front().effect == win::AudioEffectType::Reverb &&
              reopened.entries.front().effectMix == 0.35f &&
              reopened.entries.front().category == win::SoundCategory::Ambient &&
              reopened.entries.front().loop && reopened.entries.front().hasLoopPoints &&
              reopened.entries.front().loopStart == 0.01f &&
              reopened.entries.front().loopEnd == 0.09f,
          "audio processing settings should persist in the existing bank format");

    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(exportPath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    window.findChild<QPushButton*>("exportAudioBankEntryButton")->click();
    QApplication::processEvents();
    sf::SoundBuffer exported;
    check(std::filesystem::exists(exportPath) && exported.loadFromFile(exportPath) &&
              exported.getDuration().asSeconds() > 0.045f &&
              exported.getDuration().asSeconds() < 0.052f,
          "Qt export should bake trim and pitch into a shorter playable wav");
    const auto synthPath = std::filesystem::path(directory.path().toStdString()) /
                           "synth.wav";
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(synthPath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    window.findChild<QPushButton*>("generateSynthAudioButton")->click();
    QApplication::processEvents();
    sf::SoundBuffer synthesized;
    check(synthesized.loadFromFile(synthPath) &&
              synthesized.getDuration().asSeconds() > 0.3f &&
              window.findChild<QListWidget*>("audioBankEntryList")->count() == 2,
          "the Qt synthesizer should generate a WAV and register it in the active bank");
    auto* entryList = window.findChild<QListWidget*>("audioBankEntryList");
    entryList->setCurrentRow(0);
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(replacePath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    window.findChild<QPushButton*>("replaceAudioBankEntryButton")->click();
    QApplication::processEvents();
    check(std::filesystem::exists(replacePath),
          "Apply and Replace should process the specifically selected Qt bank entry");
    window.findChild<QPushButton*>("saveAudioBankButton")->click();
    win::tools::AudioBankDocument replacedBank;
    check(replacedBank.load(bankPath, &error) && replacedBank.entries.size() == 2 &&
              std::filesystem::equivalent(
                  replacedBank.resolvePath(replacedBank.entries.front(), bankPath),
                  replacePath),
          "replacing a selected entry should persist its new source in the audio bank");
    window.close();
}

void testTmxRuntimeEntityPersistence() {
    QTemporaryDir directory;
    check(directory.isValid(), "temporary map directory should be available");
    const auto mapPath = std::filesystem::path(directory.path().toStdString()) /
                         "runtime-entities.tmx";
    {
        std::ofstream file(mapPath);
        file << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                "<map version=\"1.10\" tiledversion=\"1.10.2\" orientation=\"orthogonal\" "
                "renderorder=\"right-down\" width=\"4\" height=\"4\" tilewidth=\"16\" "
                "tileheight=\"16\" infinite=\"0\" nextlayerid=\"2\" nextobjectid=\"2\">\n"
                "<objectgroup id=\"1\" name=\"Objects\">"
                "<object id=\"1\" name=\"Marker\" type=\"marker\" x=\"4\" y=\"8\" "
                "width=\"2\" height=\"2\"/>"
                "</objectgroup></map>\n";
    }

    win::tools::qt::WinToolsMainWindow window;
    window.show();
    auto* levelNavigation = window.findChild<QPushButton*>("levelNavButton");
    auto* openMapButton = window.findChild<QPushButton*>("openMapButton");
    auto* addEntityButton = window.findChild<QPushButton*>("addEntityButton");
    auto* saveMapButton = window.findChild<QPushButton*>("saveMapButton");
    check(levelNavigation && openMapButton && addEntityButton && saveMapButton,
          "the Qt map workspace should expose its open, create, and save actions");
    levelNavigation->click();
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(mapPath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    openMapButton->click();
    QApplication::processEvents();
    check(window.currentPageName() == "level",
          "opening a TMX through the Qt file dialog should enter the Level workspace");
    addEntityButton->click();
    QApplication::processEvents();
    auto* entityList = window.findChild<QListWidget*>("entityList");
    auto* entityName = window.findChild<QLineEdit*>("entityNameEdit");
    auto* entityType = window.findChild<QLineEdit*>("entityTypeEdit");
    check(entityList && entityList->count() == 1 && entityName && entityType,
          "adding a runtime entity should populate its Qt property inspector");
    entityName->setText("Village guard");
    check(QMetaObject::invokeMethod(entityName, "editingFinished",
                                    Qt::DirectConnection),
          "the entity name editor should expose its completion signal");
    entityType->setText("Character.NPC");
    check(QMetaObject::invokeMethod(entityType, "editingFinished",
                                    Qt::DirectConnection),
          "the entity type editor should expose its completion signal");
    saveMapButton->click();
    QApplication::processEvents();
    window.close();

    win::tools::TiledMapWorkspace reopened;
    std::string error;
    check(reopened.load(mapPath, &error) &&
              reopened.getRuntimeEntities().size() == 1 &&
              reopened.getRuntimeEntities().front().name == "Village guard" &&
              reopened.getRuntimeEntities().front().getProperty(
                  win::TiledRuntimeObjects::EntityTypeProperty) == "Character.NPC" &&
              std::abs(reopened.getRuntimeEntities().front().position.x - 32.f) < 0.001f,
          "TMX save/reload should preserve entity identity, type, and coordinates");
}

void testParticleWorkspaceSimulationAndConfigRoundTrip() {
    QTemporaryDir directory;
    check(directory.isValid(), "temporary particle config directory should be available");
    win::tools::qt::WinToolsMainWindow window;
    window.show();
    auto* navigation = window.findChild<QPushButton*>("particlesNavButton");
    check(navigation != nullptr, "the particle workspace should be reachable in navigation");
    navigation->click();
    QApplication::processEvents();
    check(window.currentPageName() == "particles",
          "particle navigation should open the ParticleSystem editor");

    auto* presetCombo = window.findChild<QComboBox*>("particlePresetComboBox");
    auto* addPreset = window.findChild<QPushButton*>("addParticlePresetButton");
    auto* emitterList = window.findChild<QListWidget*>("particleEmitterList");
    auto* rate = window.findChild<QDoubleSpinBox*>("particleRateSpinBox");
    auto* drag = window.findChild<QDoubleSpinBox*>("particleDragSpinBox");
    auto* turbulence = window.findChild<QDoubleSpinBox*>("particleTurbulenceSpinBox");
    auto* minSize = window.findChild<QDoubleSpinBox*>("particleMinSizeSpinBox");
    auto* maxSize = window.findChild<QDoubleSpinBox*>("particleMaxSizeSpinBox");
    auto* rotate = window.findChild<QCheckBox*>("particleRotateCheckBox");
    auto* randomSize = window.findChild<QCheckBox*>("particleSizeRandomCheckBox");
    auto* emitterWidth = window.findChild<QDoubleSpinBox*>("particleEmitterWidthSpinBox");
    auto* emitterHeight = window.findChild<QDoubleSpinBox*>("particleEmitterHeightSpinBox");
    auto* startColor = window.findChild<QPushButton*>("particleStartColorButton");
    auto* endColor = window.findChild<QPushButton*>("particleEndColorButton");
    auto* burstCount = window.findChild<QSpinBox*>("particleBurstSpinBox");
    auto* burst = window.findChild<QPushButton*>("burstParticleButton");
    auto* save = window.findChild<QPushButton*>("saveParticleConfigButton");
    auto* open = window.findChild<QPushButton*>("openParticleConfigButton");
    check(presetCombo && addPreset && emitterList && rate && drag && turbulence &&
              minSize && maxSize && rotate && randomSize && emitterWidth &&
              emitterHeight && startColor && endColor && burstCount && burst &&
              save && open,
          "the particle editor should expose core motion, appearance, shape and config controls");
    presetCombo->setCurrentIndex(static_cast<int>(win::Effects::PresetType::Fire));
    addPreset->click();
    QApplication::processEvents();
    check(emitterList->count() == 2,
          "creating a Fire preset should add a real emitter to ParticleSystem");
    const auto emitterName = emitterList->currentItem()->data(Qt::UserRole).toString().toStdString();
    check(window.particleSystem().hasEmitter(emitterName),
          "the selected Qt preset should exist in the engine ParticleSystem");

    rate->setValue(73.0);
    check(QMetaObject::invokeMethod(rate, "editingFinished", Qt::DirectConnection),
          "the emission rate editor should expose its completion signal");
    check(std::abs(window.particleSystem().getConfig(emitterName).emissionRate - 73.f) < 0.01f,
          "editing emission rate should mutate the engine config");
    drag->setValue(0.81);
    check(QMetaObject::invokeMethod(drag, "editingFinished", Qt::DirectConnection),
          "the particle drag editor should expose its completion signal");
    turbulence->setValue(9.5);
    check(QMetaObject::invokeMethod(turbulence, "editingFinished", Qt::DirectConnection),
          "the particle turbulence editor should expose its completion signal");
    minSize->setValue(3.0);
    check(QMetaObject::invokeMethod(minSize, "editingFinished", Qt::DirectConnection),
          "the random particle minimum size editor should expose its completion signal");
    maxSize->setValue(11.0);
    check(QMetaObject::invokeMethod(maxSize, "editingFinished", Qt::DirectConnection),
          "the random particle maximum size editor should expose its completion signal");
    randomSize->setChecked(true);
    rotate->setChecked(true);
    emitterWidth->setValue(72.0);
    check(QMetaObject::invokeMethod(emitterWidth, "editingFinished", Qt::DirectConnection),
          "the emitter width editor should expose its completion signal");
    emitterHeight->setValue(44.0);
    check(QMetaObject::invokeMethod(emitterHeight, "editingFinished", Qt::DirectConnection),
          "the emitter height editor should expose its completion signal");
    const auto setColor = [](QPushButton* button, const QColor& color) {
        QTimer::singleShot(0, [color] {
            auto* dialog = qobject_cast<QColorDialog*>(QApplication::activeModalWidget());
            if (dialog) {
                dialog->setCurrentColor(color);
                QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
            }
        });
        button->click();
        QApplication::processEvents();
    };
    const QColor chosenStart(240, 40, 20, 220);
    const QColor chosenEnd(30, 80, 250, 180);
    setColor(startColor, chosenStart);
    setColor(endColor, chosenEnd);
    const auto& editedConfig = window.particleSystem().getConfig(emitterName);
    check(std::abs(editedConfig.drag - 0.81f) < 0.001f &&
              std::abs(editedConfig.turbulence - 9.5f) < 0.001f &&
              editedConfig.sizeRandom && editedConfig.rotate &&
              editedConfig.minSize == 3.f && editedConfig.maxSize == 11.f &&
              editedConfig.emitterSize.x == 72.f && editedConfig.emitterSize.y == 44.f &&
              editedConfig.startColor.r == chosenStart.red() &&
              editedConfig.startColor.a == chosenStart.alpha() &&
              editedConfig.endColor.b == chosenEnd.blue() &&
              editedConfig.endColor.a == chosenEnd.alpha(),
          "the Qt inspector should apply motion, size, rotation, emitter geometry and color to ParticleSystem");
    burstCount->setValue(12);
    burst->click();
    check(window.particleSystem().getParticleCount(emitterName) > 0,
          "Burst should emit particles in the real engine simulation");
    check(save->isEnabled() &&
              emitterList->currentItem()->data(Qt::UserRole).toString().toStdString() == emitterName,
          "the emitter selected in the inspector should remain saveable");

    const auto configPath = std::filesystem::path(directory.path().toStdString()) /
                            "fire-effect.json";
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(configPath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    save->click();
    QApplication::processEvents();
    check(std::filesystem::exists(configPath),
          "the Qt save action should persist a native engine JSON config");
    check(std::abs(window.particleSystem().getConfig(emitterName).drag - 0.81f) < 0.001f &&
              window.particleSystem().getConfig(emitterName).sizeRandom &&
              window.particleSystem().getConfig(emitterName).startColor.r == chosenStart.red() &&
              window.particleSystem().getConfig(emitterName).emitterSize.y == 44.f,
          "native particle config should persist the newly editable advanced properties");
    rate->setValue(1.0);
    check(QMetaObject::invokeMethod(rate, "editingFinished", Qt::DirectConnection),
          "the emission rate editor should apply a temporary change");
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            dialog->selectFile(QString::fromStdString(configPath.string()));
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
    open->click();
    QApplication::processEvents();
    check(std::abs(window.particleSystem().getConfig(emitterName).emissionRate - 73.f) < 0.01f,
          "reopening the engine JSON config should restore its actual particle settings");
    const auto& reopenedConfig = window.particleSystem().getConfig(emitterName);
    check(std::abs(reopenedConfig.drag - 0.81f) < 0.001f &&
              std::abs(reopenedConfig.turbulence - 9.5f) < 0.001f &&
              reopenedConfig.sizeRandom && reopenedConfig.rotate &&
              reopenedConfig.minSize == 3.f && reopenedConfig.maxSize == 11.f &&
              reopenedConfig.emitterSize.x == 72.f && reopenedConfig.emitterSize.y == 44.f &&
              reopenedConfig.startColor.r == chosenStart.red() &&
              reopenedConfig.endColor.b == chosenEnd.blue(),
          "reopening native particle JSON should restore the expanded authoring properties");
    auto* preview = window.findChild<QGraphicsScene*>("particlePreviewScene");
    check(preview && preview->items().size() > 2,
          "the Qt preview should contain engine-simulated particle geometry and axes");
    window.close();
}

void testDataStudioCustomPackEditingAndPersistence() {
    QTemporaryDir directory;
    check(directory.isValid(), "temporary Data Studio directory should be available");
    win::tools::qt::WinToolsMainWindow window;
    window.show();
    auto* navigation = window.findChild<QPushButton*>("dataStudioNavButton");
    check(navigation != nullptr, "Data Studio should be reachable in the main navigation");
    navigation->click();
    QApplication::processEvents();
    check(window.currentPageName() == "data",
          "the Data Studio workspace should open from its navigation button");

    auto* packs = window.findChild<QListWidget*>("customPackList");
    auto* packId = window.findChild<QLineEdit*>("customPackIdEdit");
    auto* category = window.findChild<QLineEdit*>("customPackCategoryEdit");
    auto* strings = window.findChild<QTableWidget*>("stringValuesTable");
    auto* floats = window.findChild<QTableWidget*>("floatValuesTable");
    auto* ints = window.findChild<QTableWidget*>("intValuesTable");
    check(packs && packId && category && strings && floats && ints &&
              packs->count() == 1,
          "a new Data Studio document should start with an editable Custom Pack");
    packId->setText("encounter_tuning");
    check(QMetaObject::invokeMethod(packId, "editingFinished", Qt::DirectConnection),
          "the Custom Pack ID editor should expose its completion signal");
    category->setText("Balance");
    check(QMetaObject::invokeMethod(category, "editingFinished", Qt::DirectConnection),
          "the Custom Pack category editor should expose its completion signal");

    window.findChild<QPushButton*>("addStringValueButton")->click();
    check(strings->rowCount() == 1, "the string table should add an editable key/value row");
    strings->item(0, 0)->setText("enemy_name");
    strings->item(0, 1)->setText("Forest Warden");
    window.findChild<QPushButton*>("addStringValueButton")->click();
    check(strings->rowCount() == 2,
          "the string value table should allow adding a second editable row");
    strings->item(1, 0)->setText("enemy_name");
    strings->item(1, 1)->setText("Duplicate");
    check(window.dataStudioDocument().customPacks.front().strings.at("enemy_name") ==
              "Forest Warden" &&
              window.findChild<QLabel*>("dataDocumentStatusLabel")->text()
                  .contains("uniques"),
          "duplicate typed keys should be rejected without overwriting the valid value");
    strings->item(1, 0)->setText("enemy_alias");
    strings->item(1, 1)->setText("Warden");
    window.findChild<QPushButton*>("addFloatValueButton")->click();
    check(floats->rowCount() == 1, "the float table should add an editable key/value row");
    floats->item(0, 0)->setText("walk_speed");
    floats->item(0, 1)->setText("1.25");
    window.findChild<QPushButton*>("addIntValueButton")->click();
    check(ints->rowCount() == 1, "the integer table should add an editable key/value row");
    ints->item(0, 0)->setText("health");
    ints->item(0, 1)->setText("250");

    const auto& document = window.dataStudioDocument();
    check(document.customPacks.size() == 1 &&
              document.customPacks.front().id == "encounter_tuning" &&
              document.customPacks.front().category == "Balance" &&
              document.customPacks.front().strings.at("enemy_name") == "Forest Warden" &&
              document.customPacks.front().strings.at("enemy_alias") == "Warden" &&
              std::abs(document.customPacks.front().floats.at("walk_speed") - 1.25f) < 0.001f &&
              document.customPacks.front().ints.at("health") == 250,
          "editing Qt tables should mutate the typed DataStudioDocument Custom Pack");

    const auto path = std::filesystem::path(directory.path().toStdString()) /
                      "project.wtdata.json";
    std::string error;
    check(document.save(path, &error), "DataStudioDocument should save its real JSON format");
    win::tools::DataStudioDocument reopened;
    check(reopened.load(path, &error) &&
              reopened.customPacks.size() == 1 &&
              reopened.customPacks.front().strings.at("enemy_name") == "Forest Warden" &&
              reopened.customPacks.front().strings.at("enemy_alias") == "Warden" &&
              std::abs(reopened.customPacks.front().floats.at("walk_speed") - 1.25f) < 0.001f &&
              reopened.customPacks.front().ints.at("health") == 250,
          "Data Studio JSON should round-trip the typed Custom Pack values");
    window.close();
}

} // namespace

void testDataStudioGameDataAuthoring() {
    QTemporaryDir directory;
    check(directory.isValid(), "temporary game data directory should be available");
    win::tools::qt::WinToolsMainWindow window;
    window.show();
    auto* navigation = window.findChild<QPushButton*>("gameDataNavButton");
    check(navigation != nullptr, "extended engine data should be navigable");
    navigation->click();
    QApplication::processEvents();
    check(window.currentPageName() == "gameData",
          "the extended data workspace should open from navigation");

    window.findChild<QPushButton*>("addQuestObjectButton")->click();
    auto* quests = window.findChild<QListWidget*>("questObjectList");
    auto* questJson = window.findChild<QPlainTextEdit*>("questJsonEdit");
    auto* applyQuest = window.findChild<QPushButton*>("applyQuestJsonButton");
    check(quests && questJson && applyQuest && quests->count() == 1,
          "a new data document should create an editable quest object");
    questJson->setPlainText(
        R"({"id":"quest_boss","title":"Defeat the guardian","description":"Win the encounter","type":0,"min_level":2,"time_limit_sec":0.0,"repeatable":false,"auto_accept":true,"start_sound_id":"quest_start","complete_sound_id":"quest_done","prerequisites":["quest_intro"],"objectives":[{"id":"collect_gems","type":0,"description":"Collect gems","target":"gem","required":3,"optional":false}],"rewards":[{"type":0,"target":"gold","amount":50}],"custom_data":{"source":"qt"}})");
    applyQuest->click();
    const auto& document = window.dataStudioDocument();
    check(document.quests.size() == 1 &&
              document.quests.front().title == "Defeat the guardian" &&
              document.quests.front().objectives.size() == 1 &&
              document.quests.front().objectives.front().required == 3 &&
              document.quests.front().rewards.size() == 1 &&
              document.quests.front().rewards.front().amount == 50 &&
              document.quests.front().prerequisites.front() == "quest_intro",
          "applying a quest should validate and mutate nested engine objectives, rewards and prerequisites");
    window.findChild<QPushButton*>("addDialogueObjectButton")->click();
    window.findChild<QPushButton*>("addAchievementObjectButton")->click();
    window.findChild<QPushButton*>("addTransitionObjectButton")->click();
    window.findChild<QPushButton*>("addLightNovelCharacterButton")->click();
    window.findChild<QPushButton*>("addLightNovelSceneButton")->click();
    auto* sceneJson = window.findChild<QPlainTextEdit*>("lightNovelSceneJsonEdit");
    check(sceneJson != nullptr, "light-novel scenes should expose their nested lines editor");
    sceneJson->setPlainText(
        R"({"id":"intro","title":"Opening","lines":[{"speaker_id":"hero","text":"Welcome","bg_id":"forest","music_id":"theme","sfx_id":"wind","vfx_id":"spark","commands":[{"char_id":"hero","action":0,"pos":2,"expression":"happy","flip_x":false}],"choices":[{"text":"Continue","next":"node_2","condition_type":0,"condition_key":"","condition_val":"","action_type":0,"action_key":"","action_val":""}]}]})");
    window.findChild<QPushButton*>("applyLightNovelSceneJsonButton")->click();
    check(window.dataStudioDocument().dialogues.size() == 1 &&
              window.dataStudioDocument().achievements.size() == 1 &&
              window.dataStudioDocument().transitions.size() == 1 &&
              window.dataStudioDocument().lnCharacters.size() == 1 &&
              window.dataStudioDocument().lnScenes.size() == 1 &&
              window.dataStudioDocument().lnScenes.front().lines.front().commands.size() == 1 &&
              window.dataStudioDocument().lnScenes.front().lines.front().choices.front().nextNodeId ==
                  "node_2",
          "the extended data workspace should author dialogue, light-novel, achievement and effect data");
    const auto path = std::filesystem::path(directory.path().toStdString()) /
                      "game-data.wtdata.json";
    std::string error;
    check(window.dataStudioDocument().save(path, &error),
          "all advanced Data Studio objects should save in the shared project format");
    win::tools::DataStudioDocument reopened;
    check(reopened.load(path, &error) && reopened.quests.size() == 1 &&
              reopened.quests.front().objectives.front().required == 3 &&
              reopened.dialogues.size() == 1 && reopened.achievements.size() == 1 &&
              reopened.transitions.size() == 1 && reopened.lnCharacters.size() == 1 &&
              reopened.lnScenes.size() == 1 &&
              reopened.lnScenes.front().lines.front().commands.size() == 1,
          "dialogue, quest, achievement, transition and light-novel data should persist and reopen");
    window.close();
}

int main(int argc, char* argv[]) {
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    try {
        testHomeNavigation();
        testFightingCharacterDocumentLifecycle();
        testAnimationLifecycleAndFrameDeletion();
        testAnimationCutterTimelineAndHistory();
        testEntityColliderAuthoringAndPersistence();
        testAudioSeekAndReverseSemantics();
        testAudioBankEditingAndProcessedExport();
        testTmxRuntimeEntityPersistence();
        testParticleWorkspaceSimulationAndConfigRoundTrip();
        testDataStudioCustomPackEditingAndPersistence();
        testDataStudioGameDataAuthoring();
        std::cout << "WinToolsQtTests passed\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "WinToolsQtTests failed: " << exception.what() << '\n';
        return 1;
    }
}
