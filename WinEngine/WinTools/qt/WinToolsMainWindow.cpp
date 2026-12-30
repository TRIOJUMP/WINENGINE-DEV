#include "WinToolsMainWindow.hpp"

#include "GridGraphicsView.hpp"
#include "WaveformWidget.hpp"

#include "ui_AnimationPage.h"
#include "ui_AudioPage.h"
#include "ui_DataStudioPage.h"
#include "ui_EntityPage.h"
#include "ui_FightingCharacterPage.h"
#include "ui_GameDataPage.h"
#include "ui_HomePage.h"
#include "ui_LevelPage.h"
#include "ui_ParticlePage.h"
#include "ui_WinToolsMainWindow.h"

#include <QAction>
#include <QColorDialog>
#include <QFileDialog>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGraphicsLineItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QGraphicsTextItem>
#include <QKeySequence>
#include <QListWidget>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QScreen>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QPolygonF>
#include <QColor>

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace win::tools::qt {
namespace {

template <typename Form>
QWidget* makeForm(QWidget* parent, Form* uiForm) {
    auto* page = new QWidget(parent);
    uiForm->setupUi(page);
    return page;
}

std::filesystem::path pathFromQString(const QString& path) {
    const QByteArray encoded = path.toUtf8();
    return std::filesystem::u8path(encoded.constData());
}

QString pathLabel(const std::filesystem::path& path) {
    const auto encoded = path.u8string();
    return QString::fromUtf8(encoded.c_str());
}

class ColliderPolygonItem final : public QGraphicsPolygonItem {
public:
    ColliderPolygonItem(const QPolygonF& polygon, const QPen& pen,
                        const QBrush& brush, QWidget* context,
                        std::function<void(QPointF)> moved)
        : QGraphicsPolygonItem(polygon), m_context(context), m_moved(std::move(moved)) {
        setPen(pen);
        setBrush(brush);
        setFlags(ItemIsSelectable | ItemIsMovable);
    }

protected:
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override {
        QGraphicsPolygonItem::mouseReleaseEvent(event);
        const QPointF delta = pos();
        if (delta.isNull()) return;
        const auto callback = m_moved;
        QTimer::singleShot(0, m_context, [callback, delta] { callback(delta); });
    }

private:
    QWidget* m_context;
    std::function<void(QPointF)> m_moved;
};

class ColliderLineItem final : public QGraphicsLineItem {
public:
    ColliderLineItem(const QLineF& line, const QPen& pen, QWidget* context,
                     std::function<void(QPointF)> moved)
        : QGraphicsLineItem(line), m_context(context), m_moved(std::move(moved)) {
        setPen(pen);
        setFlags(ItemIsSelectable | ItemIsMovable);
    }

protected:
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override {
        QGraphicsLineItem::mouseReleaseEvent(event);
        const QPointF delta = pos();
        if (delta.isNull()) return;
        const auto callback = m_moved;
        QTimer::singleShot(0, m_context, [callback, delta] { callback(delta); });
    }

private:
    QWidget* m_context;
    std::function<void(QPointF)> m_moved;
};

class ColliderVertexHandle final : public QGraphicsEllipseItem {
public:
    ColliderVertexHandle(const QRectF& rect, const QPen& pen, const QBrush& brush,
                         QWidget* context, std::function<void(QPointF)> moved)
        : QGraphicsEllipseItem(rect), m_context(context), m_moved(std::move(moved)) {
        setPen(pen);
        setBrush(brush);
        setFlags(ItemIsSelectable | ItemIsMovable);
        setZValue(10);
    }

protected:
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override {
        QGraphicsEllipseItem::mouseReleaseEvent(event);
        const QPointF position = scenePos();
        const auto callback = m_moved;
        QTimer::singleShot(0, m_context, [callback, position] { callback(position); });
    }

private:
    QWidget* m_context;
    std::function<void(QPointF)> m_moved;
};

} // namespace

WinToolsMainWindow::WinToolsMainWindow(QWidget* parent)
    : QMainWindow(parent),
      ui(new Ui::WinToolsMainWindow),
      m_audioPreview(&m_audioManager) {
    ui->setupUi(this);
    m_particleSystem.addPreset("spark_demo", win::Effects::PresetType::Spark, {0.f, 0.f});
    m_particleSystem.getEmitter("spark_demo").active = false;
    m_audioBank.bindAudioManager(&m_audioManager);
    if (const auto* screen = QGuiApplication::primaryScreen()) {
        const QSize available = screen->availableGeometry().size();
        setMinimumSize(std::min(800, available.width()),
                       std::min(500, available.height()));
        resize(std::min(1280, available.width()),
               std::min(800, available.height()));
    }
    ui->mainLayout->setStretch(0, 0);
    ui->mainLayout->setStretch(1, 1);
    setStyleSheet(
        "QMainWindow, QWidget { background: #171c24; color: #e6edf3; }"
        "QPushButton { background: #263345; border: 1px solid #3b4b60; "
        "border-radius: 5px; padding: 8px 12px; }"
        "QPushButton:hover { background: #33465e; }"
        "QLineEdit, QListWidget, QDoubleSpinBox { background: #11161d; "
        "border: 1px solid #39485c; border-radius: 4px; padding: 5px; }"
        "QMenuBar, QMenu { background: #202a37; }"
        "QMenuBar::item:selected, QMenu::item:selected { background: #33465e; }"
        "QStatusBar { background: #202a37; }");
    createPages();
    createMenus();
    connectUi();

    m_audioUi->reverseAudioCheck->setEnabled(false);
    m_audioUi->audioStatusLabel->setText(
        tr("L’AudioManager démarre uniquement à l’ouverture d’un fichier audio."));

    auto* audioTimer = new QTimer(this);
    connect(audioTimer, &QTimer::timeout, this, [this] {
        m_audioBank.update();
        if (!m_audioPreview.path().empty()) {
            refreshAudio();
        }
    });
    audioTimer->start(40);
    m_animationTimer = new QTimer(this);
    connect(m_animationTimer, &QTimer::timeout, this, [this] {
        const auto count = static_cast<int>(m_animation.document().frames.size());
        if (count < 2) {
            toggleAnimationPlayback();
            return;
        }
        const int next = (m_animation.selectedFrame() + 1) % count;
        m_animationUi->frameList->setCurrentRow(next);
        m_animationTimer->setInterval(static_cast<int>(
            m_animation.document().frames[static_cast<std::size_t>(next)].duration * 1000.f));
    });
    m_particleTimer = new QTimer(this);
    connect(m_particleTimer, &QTimer::timeout, this, [this] {
        m_particleSystem.update(1.f / 30.f);
        refreshParticles();
    });
    m_particleTimer->start(33);
    newDataStudioDocument();

    ui->workspaceStack->setCurrentWidget(m_homePage);
    refreshParticles();
    setStatus(tr("Prêt — choisissez un atelier."));
}

WinToolsMainWindow::~WinToolsMainWindow() {
    delete m_homeUi;
    delete m_animationUi;
    delete m_levelUi;
    delete m_entityUi;
    delete m_audioUi;
    delete m_particleUi;
    delete m_dataStudioUi;
    delete m_fighterUi;
    delete m_gameDataUi;
    delete ui;
}

void WinToolsMainWindow::createPages() {
    m_homeUi = new Ui::HomePage;
    m_animationUi = new Ui::AnimationPage;
    m_levelUi = new Ui::LevelPage;
    m_entityUi = new Ui::EntityPage;
    m_audioUi = new Ui::AudioPage;
    m_particleUi = new Ui::ParticlePage;
    m_dataStudioUi = new Ui::DataStudioPage;
    m_fighterUi = new Ui::FightingCharacterPage;
    m_gameDataUi = new Ui::GameDataPage;
    m_homePage = makeForm(ui->workspaceStack, m_homeUi);
    m_animationPage = makeForm(ui->workspaceStack, m_animationUi);
    m_levelPage = makeForm(ui->workspaceStack, m_levelUi);
    m_entityPage = makeForm(ui->workspaceStack, m_entityUi);
    m_audioPage = makeForm(ui->workspaceStack, m_audioUi);
    m_particlePage = makeForm(ui->workspaceStack, m_particleUi);
    m_dataStudioPage = makeForm(ui->workspaceStack, m_dataStudioUi);
    m_fighterPage = makeForm(ui->workspaceStack, m_fighterUi);
    m_gameDataPage = makeForm(ui->workspaceStack, m_gameDataUi);
    ui->workspaceStack->addWidget(m_homePage);
    ui->workspaceStack->addWidget(m_animationPage);
    ui->workspaceStack->addWidget(m_levelPage);
    ui->workspaceStack->addWidget(m_entityPage);
    ui->workspaceStack->addWidget(m_audioPage);
    ui->workspaceStack->addWidget(m_particlePage);
    ui->workspaceStack->addWidget(m_dataStudioPage);
    ui->workspaceStack->addWidget(m_fighterPage);
    ui->workspaceStack->addWidget(m_gameDataPage);
    m_homeUi->actionsGrid->setColumnStretch(0, 0);
    for (auto* action : m_homePage->findChildren<QPushButton*>()) {
        action->setMaximumWidth(520);
        m_homeUi->actionsGrid->setAlignment(action, Qt::AlignLeft);
    }
    m_homeUi->homeDescription->setMaximumWidth(560);

    auto* animationHostLayout = new QVBoxLayout(m_animationUi->animationViewportHost);
    animationHostLayout->setContentsMargins(0, 0, 0, 0);
    m_animationView = new GridGraphicsView(m_animationUi->animationViewportHost);
    m_animationScene = new QGraphicsScene(m_animationView);
    m_animationScene->setObjectName("animationPreviewScene");
    m_animationView->setScene(m_animationScene);
    animationHostLayout->addWidget(m_animationView);

    auto* levelHostLayout = new QVBoxLayout(m_levelUi->levelViewportHost);
    levelHostLayout->setContentsMargins(0, 0, 0, 0);
    m_levelView = new GridGraphicsView(m_levelUi->levelViewportHost);
    m_levelScene = new QGraphicsScene(m_levelView);
    m_levelView->setScene(m_levelScene);
    levelHostLayout->addWidget(m_levelView);

    auto* entityHostLayout = new QVBoxLayout(m_entityUi->entityViewportHost);
    entityHostLayout->setContentsMargins(0, 0, 0, 0);
    m_entityView = new GridGraphicsView(m_entityUi->entityViewportHost);
    m_entityView->setObjectName("entityPreviewView");
    m_entityScene = new QGraphicsScene(m_entityView);
    m_entityScene->setObjectName("entityPreviewScene");
    m_entityView->setScene(m_entityScene);
    entityHostLayout->addWidget(m_entityView);
    auto* entityInspectorScroll = new QScrollArea(m_entityUi->entitySplitter);
    entityInspectorScroll->setWidgetResizable(true);
    entityInspectorScroll->setFrameShape(QFrame::NoFrame);
    auto* entityInspector = m_entityUi->entitySplitter->replaceWidget(
        1, entityInspectorScroll);
    entityInspectorScroll->setWidget(entityInspector);
    auto* audioInspectorScroll = new QScrollArea(m_audioUi->audioBankSplitter);
    audioInspectorScroll->setWidgetResizable(true);
    audioInspectorScroll->setFrameShape(QFrame::NoFrame);
    auto* audioInspector = m_audioUi->audioBankSplitter->replaceWidget(
        1, audioInspectorScroll);
    audioInspectorScroll->setWidget(audioInspector);
    auto* particleInspectorScroll = new QScrollArea(m_particleUi->particleSplitter);
    particleInspectorScroll->setWidgetResizable(true);
    particleInspectorScroll->setFrameShape(QFrame::NoFrame);
    auto* particleInspector = m_particleUi->particleSplitter->replaceWidget(
        1, particleInspectorScroll);
    particleInspectorScroll->setWidget(particleInspector);

    auto* waveformLayout = new QVBoxLayout(m_audioUi->waveformHost);
    waveformLayout->setContentsMargins(0, 0, 0, 0);
    m_waveform = new WaveformWidget(m_audioUi->waveformHost);
    waveformLayout->addWidget(m_waveform);

    auto* particleHostLayout = new QVBoxLayout(m_particleUi->particlePreviewHost);
    particleHostLayout->setContentsMargins(0, 0, 0, 0);
    auto* particleView = new GridGraphicsView(m_particleUi->particlePreviewHost);
    m_particleScene = new QGraphicsScene(particleView);
    m_particleScene->setObjectName("particlePreviewScene");
    particleView->setScene(m_particleScene);
    particleHostLayout->addWidget(particleView);

    for (auto* table : {m_dataStudioUi->stringValuesTable,
                        m_dataStudioUi->floatValuesTable,
                        m_dataStudioUi->intValuesTable}) {
        table->setColumnCount(2);
        table->setHorizontalHeaderLabels({tr("Clé"), tr("Valeur")});
        table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setAlternatingRowColors(true);
    }
    for (auto* table : {m_entityUi->colliderVerticesTable,
                        m_entityUi->entityCustomPropertiesTable,
                        m_entityUi->entitySoundsTable,
                        m_entityUi->entityEffectsTable}) {
        table->setColumnCount(2);
        table->setHorizontalHeaderLabels({tr("Clé / X"), tr("Valeur / Y")});
        table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setAlternatingRowColors(true);
    }
    for (auto* table : {m_fighterUi->fighterHitboxTable,
                        m_fighterUi->fighterHurtboxTable,
                        m_fighterUi->fighterPushboxTable}) {
        table->setColumnCount(8);
        table->setHorizontalHeaderLabels({tr("ID"), tr("X"), tr("Y"), tr("W"),
            tr("H"), tr("Damage"), tr("Start"), tr("End")});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        table->horizontalHeader()->setStretchLastSection(true);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setAlternatingRowColors(true);
    }
    auto* fighterPreviewLayout = new QVBoxLayout(m_fighterUi->fighterPreviewHost);
    fighterPreviewLayout->setContentsMargins(0, 0, 0, 0);
    auto* fighterView = new GridGraphicsView(m_fighterUi->fighterPreviewHost);
    m_fighterScene = new QGraphicsScene(fighterView);
    m_fighterScene->setObjectName("fighterColliderPreviewScene");
    fighterView->setScene(m_fighterScene);
    fighterPreviewLayout->addWidget(fighterView);
}

void WinToolsMainWindow::createMenus() {
    auto* fileMenu = menuBar()->addMenu(tr("&Fichier"));
    auto* newAction = fileMenu->addAction(tr("Nouvelle animation vide"));
    newAction->setShortcut(QKeySequence::New);
    connect(newAction, &QAction::triggered, this, [this] {
        m_animation.createEmpty();
        refreshAnimation();
        navigateTo("animation");
    });
    auto* presetAction = fileMenu->addAction(tr("Créer depuis le preset Idle"));
    connect(presetAction, &QAction::triggered, this, [this] {
        std::string error;
        if (!m_animation.createIdlePreset(&error)) {
            showError(QString::fromStdString(error));
            return;
        }
        refreshAnimation();
        navigateTo("animation");
    });
    fileMenu->addSeparator();
    auto* openAction = fileMenu->addAction(tr("Ouvrir une animation…"));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, [this] { chooseAnimation(); });
    auto* saveAction = fileMenu->addAction(tr("Enregistrer"));
    saveAction->setShortcut(QKeySequence::Save);
    connect(saveAction, &QAction::triggered, this, [this] { saveAnimation(false); });
    auto* saveAsAction = fileMenu->addAction(tr("Enregistrer sous…"));
    saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(saveAsAction, &QAction::triggered, this, [this] { saveAnimation(true); });
    fileMenu->addSeparator();
    auto* newDataAction = fileMenu->addAction(tr("Nouveau Custom Pack Studio Données"));
    connect(newDataAction, &QAction::triggered,
            this, [this] { newDataStudioDocument(); });
    auto* openDataAction = fileMenu->addAction(tr("Ouvrir les données du projet…"));
    connect(openDataAction, &QAction::triggered,
            this, [this] { openDataStudioDocument(); });
    auto* saveDataAction = fileMenu->addAction(tr("Enregistrer les données du projet"));
    connect(saveDataAction, &QAction::triggered,
            this, [this] { saveDataStudioDocument(false); });
    auto* newFighterAction = fileMenu->addAction(tr("Nouveau FightingCharacter"));
    connect(newFighterAction, &QAction::triggered,
            this, [this] { newFighterCharacter(); });
    auto* openFighterAction = fileMenu->addAction(tr("Ouvrir un FightingCharacter…"));
    connect(openFighterAction, &QAction::triggered,
            this, [this] { chooseFighterCharacter(); });
    auto* saveFighterAction = fileMenu->addAction(tr("Enregistrer le FightingCharacter"));
    connect(saveFighterAction, &QAction::triggered,
            this, [this] { saveFighterCharacter(false); });
    fileMenu->addSeparator();
    auto* newEntityAction = fileMenu->addAction(tr("Nouvelle entité"));
    connect(newEntityAction, &QAction::triggered, this, [this] {
        m_entity.createEmpty();
        refreshEntity();
        navigateTo("entity");
    });
    auto* openEntityAction = fileMenu->addAction(tr("Ouvrir une entité…"));
    connect(openEntityAction, &QAction::triggered, this, [this] { chooseEntity(); });
    auto* saveEntityAction = fileMenu->addAction(tr("Enregistrer l’entité"));
    connect(saveEntityAction, &QAction::triggered, this, [this] { saveEntity(false); });

    auto* workspaceMenu = menuBar()->addMenu(tr("&Ateliers"));
    for (const auto& entry : {
             std::pair<QString, QString>{tr("Accueil"), "home"},
             {tr("Animation"), "animation"},
             {tr("Entité / Niveau"), "level"},
             {tr("Profil d’entité"), "entity"},
             {tr("Audio"), "audio"},
             {tr("Particules / VFX"), "particles"},
             {tr("Studio Données"), "data"},
             {tr("FightingCharacter"), "fighter"},
             {tr("Dialogues / Quêtes / Succès / FX"), "gameData"}}) {
        auto* action = workspaceMenu->addAction(entry.first);
        connect(action, &QAction::triggered, this,
                [this, page = entry.second] { navigateTo(page); });
    }

    auto* editMenu = menuBar()->addMenu(tr("&Édition"));
    auto* undoAnimation = editMenu->addAction(tr("Annuler l’édition d’animation"));
    undoAnimation->setShortcut(QKeySequence::Undo);
    connect(undoAnimation, &QAction::triggered, this, [this] {
        if (m_animation.undo()) refreshAnimation();
    });
    auto* redoAnimation = editMenu->addAction(tr("Rétablir l’édition d’animation"));
    redoAnimation->setShortcut(QKeySequence::Redo);
    connect(redoAnimation, &QAction::triggered, this, [this] {
        if (m_animation.redo()) refreshAnimation();
    });
}

void WinToolsMainWindow::connectUi() {
    connect(ui->homeNavButton, &QPushButton::clicked,
            this, [this] { navigateTo("home"); });
    connect(ui->animationNavButton, &QPushButton::clicked,
            this, [this] { showAnimation(); });
    connect(ui->levelNavButton, &QPushButton::clicked,
            this, [this] { navigateTo("level"); });
    connect(ui->entityNavButton, &QPushButton::clicked,
            this, [this] { navigateTo("entity"); });
    connect(ui->audioNavButton, &QPushButton::clicked,
            this, [this] { navigateTo("audio"); });
    connect(ui->particlesNavButton, &QPushButton::clicked,
            this, [this] { navigateTo("particles"); });
    connect(ui->dataStudioNavButton, &QPushButton::clicked,
            this, [this] { navigateTo("data"); });

    connect(m_homeUi->newAnimationButton, &QPushButton::clicked, this, [this] {
        m_animation.createEmpty();
        refreshAnimation();
        showAnimation();
    });
    connect(m_homeUi->idlePresetButton, &QPushButton::clicked, this, [this] {
        std::string error;
        if (!m_animation.createIdlePreset(&error)) {
            showError(QString::fromStdString(error));
            return;
        }
        refreshAnimation();
        showAnimation();
    });
    connect(m_homeUi->openAnimationButton, &QPushButton::clicked,
            this, [this] { chooseAnimation(); });
    connect(m_homeUi->openLevelButton, &QPushButton::clicked,
            this, [this] { chooseMap(); });
    connect(m_homeUi->entityWorkspaceButton, &QPushButton::clicked,
            this, [this] { navigateTo("entity"); });
    connect(m_homeUi->openAudioButton, &QPushButton::clicked,
            this, [this] { navigateTo("audio"); });

    connect(m_animationUi->emptyAnimationButton, &QPushButton::clicked, this, [this] {
        m_animation.createEmpty();
        refreshAnimation();
    });
    connect(m_animationUi->idlePresetButton, &QPushButton::clicked, this, [this] {
        std::string error;
        if (!m_animation.createIdlePreset(&error)) {
            showError(QString::fromStdString(error));
            return;
        }
        refreshAnimation();
    });
    connect(m_animationUi->openAnimationButton, &QPushButton::clicked,
            this, [this] { chooseAnimation(); });
    connect(m_animationUi->saveAnimationButton, &QPushButton::clicked,
            this, [this] { saveAnimation(false); });
    connect(m_animationUi->saveAsAnimationButton, &QPushButton::clicked,
            this, [this] { saveAnimation(true); });
    connect(m_animationUi->addFrameButton, &QPushButton::clicked,
            this, [this] { addFrame(); });
    connect(m_animationUi->removeFrameButton, &QPushButton::clicked,
            this, [this] { removeSelectedFrame(); });
    connect(m_animationUi->cutSpritesheetButton, &QPushButton::clicked,
            this, [this] { cutAnimationSpritesheet(); });
    connect(m_animationUi->animationTimelineSlider, &QSlider::valueChanged,
            this, [this](int index) { selectAnimationFrame(index); });
    connect(m_animationUi->playAnimationButton, &QPushButton::clicked,
            this, [this] { toggleAnimationPlayback(); });
    connect(m_animationUi->onionSkinCheckBox, &QCheckBox::toggled, this, [this](bool enabled) {
        m_showOnionSkin = enabled;
        refreshAnimation();
    });
    connect(m_animationUi->frameList, &QListWidget::currentRowChanged,
            this, [this](int row) {
                m_animation.setSelectedFrame(row);
                refreshAnimation();
            });
    connect(m_animationUi->frameDurationSpinBox,
            qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, [this](double value) {
                const int row = m_animation.selectedFrame();
                if (row >= 0) {
                    m_animation.setFrameDuration(static_cast<std::size_t>(row),
                                                 static_cast<float>(value));
                    refreshAnimation();
                }
            });
    connect(m_animationUi->frameNameEdit, &QLineEdit::editingFinished,
            this, [this] {
                const int row = m_animation.selectedFrame();
                if (row >= 0 &&
                    m_animation.setFrameName(static_cast<std::size_t>(row),
                        m_animationUi->frameNameEdit->text().toStdString())) {
                    refreshAnimation();
                }
            });
    const auto applyFrameRect = [this] {
        const int row = m_animation.selectedFrame();
        if (row < 0) return;
        const sf::IntRect rect(
            {m_animationUi->frameXSpinBox->value(),
             m_animationUi->frameYSpinBox->value()},
            {m_animationUi->frameWidthSpinBox->value(),
             m_animationUi->frameHeightSpinBox->value()});
        if (!m_animation.setFrameRect(static_cast<std::size_t>(row), rect)) {
            showError(tr("La source d’une frame doit être positive, non vide et rester dans la spritesheet."));
            refreshAnimation();
            return;
        }
        refreshAnimation();
    };
    for (auto* control : {m_animationUi->frameXSpinBox,
                          m_animationUi->frameYSpinBox,
                          m_animationUi->frameWidthSpinBox,
                          m_animationUi->frameHeightSpinBox}) {
        connect(control, &QSpinBox::editingFinished, this, applyFrameRect);
    }
    const auto applyFramePivot = [this] {
        const int row = m_animation.selectedFrame();
        if (row < 0) return;
        const sf::Vector2f pivot{
            static_cast<float>(m_animationUi->framePivotXSpinBox->value()),
            static_cast<float>(m_animationUi->framePivotYSpinBox->value())};
        if (!m_animation.setFramePivot(static_cast<std::size_t>(row), pivot)) {
            showError(tr("Le pivot de frame doit être une valeur finie."));
            refreshAnimation();
            return;
        }
        refreshAnimation();
    };
    connect(m_animationUi->framePivotXSpinBox,
            &QDoubleSpinBox::editingFinished, this, applyFramePivot);
    connect(m_animationUi->framePivotYSpinBox,
            &QDoubleSpinBox::editingFinished, this, applyFramePivot);
    connect(m_animationUi->clipNameEdit, &QLineEdit::editingFinished, this, [this] {
        const auto text = m_animationUi->clipNameEdit->text().trimmed();
        if (!text.isEmpty() && m_animation.setClipName(text.toStdString())) {
            refreshAnimation();
        }
    });

    connect(m_levelUi->openMapButton, &QPushButton::clicked,
            this, [this] { chooseMap(); });
    connect(m_levelUi->saveMapButton, &QPushButton::clicked,
            this, [this] { saveMap(); });
    connect(m_levelUi->addEntityButton, &QPushButton::clicked,
            this, [this] { addEntity(); });
    connect(m_levelUi->removeEntityButton, &QPushButton::clicked,
            this, [this] { removeSelectedEntity(); });
    connect(m_levelUi->entityList, &QListWidget::currentRowChanged,
            this, [this](int row) {
                if (row >= 0) {
                    auto items = m_levelScene->items();
                    for (auto* item : items) item->setSelected(false);
                    for (auto* item : items) {
                        if (item->data(0).isValid() && item->data(0).toInt() == row) {
                            item->setSelected(true);
                            break;
                        }
                    }
                }
                refreshEntityProperties();
            });
    connect(m_levelUi->entityNameEdit, &QLineEdit::editingFinished, this, [this] {
        const int row = m_levelUi->entityList->currentRow();
        if (row < 0) return;
        if (!m_level.setEntityName(static_cast<std::size_t>(row),
                                   m_levelUi->entityNameEdit->text().toStdString())) {
            showError(tr("Le nom d’une entité runtime ne peut pas être vide."));
        }
        refreshLevel();
    });
    connect(m_levelUi->entityTypeEdit, &QLineEdit::editingFinished, this, [this] {
        const int row = m_levelUi->entityList->currentRow();
        if (row < 0) return;
        if (!m_level.setEntityType(static_cast<std::size_t>(row),
                                   m_levelUi->entityTypeEdit->text().toStdString())) {
            showError(tr("Le type moteur d’une entité runtime ne peut pas être vide."));
        }
        refreshLevel();
    });

    connect(m_entityUi->newEntityButton, &QPushButton::clicked, this, [this] {
        m_entity.createEmpty();
        refreshEntity();
    });
    connect(m_entityUi->openEntityButton, &QPushButton::clicked,
            this, [this] { chooseEntity(); });
    connect(m_entityUi->saveEntityButton, &QPushButton::clicked,
            this, [this] { saveEntity(false); });
    connect(m_entityUi->saveAsEntityButton, &QPushButton::clicked,
            this, [this] { saveEntity(true); });
    connect(m_entityUi->entityProfileNameEdit, &QLineEdit::editingFinished, this, [this] {
        if (!m_entity.setName(m_entityUi->entityProfileNameEdit->text().trimmed().toStdString())) {
            showError(tr("Le nom de l’entité ne peut pas être vide."));
        }
        refreshEntity();
    });
    connect(m_entityUi->colliderList, &QListWidget::currentRowChanged,
            this, [this](int) { refreshColliderProperties(); });
    connect(m_entityUi->addBoxColliderButton, &QPushButton::clicked, this, [this] {
        addCollider(EntityColliderShape::Box);
    });
    connect(m_entityUi->addCircleColliderButton, &QPushButton::clicked, this, [this] {
        addCollider(EntityColliderShape::Circle);
    });
    connect(m_entityUi->addCapsuleColliderButton, &QPushButton::clicked, this, [this] {
        addCollider(EntityColliderShape::Capsule);
    });
    connect(m_entityUi->removeColliderButton, &QPushButton::clicked, this, [this] {
        const int row = m_entityUi->colliderList->currentRow();
        if (row >= 0) {
            m_entity.removeCollider(static_cast<std::size_t>(row));
            refreshEntity();
        }
    });
    connect(m_entityUi->colliderNameEdit, &QLineEdit::editingFinished,
            this, [this] { applyColliderProperties(); });
    connect(m_entityUi->colliderSemanticEdit, &QLineEdit::editingFinished,
            this, [this] { applyColliderProperties(); });
    for (auto* control : {m_entityUi->colliderOffsetXSpinBox,
                          m_entityUi->colliderOffsetYSpinBox,
                          m_entityUi->colliderRotationSpinBox,
                          m_entityUi->colliderWidthSpinBox,
                          m_entityUi->colliderHeightSpinBox,
                          m_entityUi->colliderRadiusSpinBox}) {
        connect(control, &QDoubleSpinBox::editingFinished,
                this, [this] { applyColliderProperties(); });
    }
    connect(m_entityUi->colliderTriggerCheckBox, &QCheckBox::toggled,
            this, [this] { applyColliderProperties(); });
    connect(m_entityUi->applyEntityArchetypeButton, &QPushButton::clicked, this, [this] {
        m_entity.applyArchetype(m_entityUi->entityArchetypeComboBox->currentIndex());
        refreshEntity();
        if (!m_entity.profile().colliders.empty()) {
            m_entityUi->colliderList->setCurrentRow(
                static_cast<int>(m_entity.profile().colliders.size()) - 1);
        }
    });
    for (auto* control : {m_entityUi->entityAnimationProjectEdit,
                          m_entityUi->entityDefaultClipEdit,
                          m_entityUi->entityFightingCharacterEdit}) {
        connect(control, &QLineEdit::editingFinished,
                this, [this] { applyEntityLinks(); });
    }
    connect(m_entityUi->colliderVerticesTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) { applyColliderVertices(); });
    connect(m_entityUi->addColliderVertexButton, &QPushButton::clicked, this, [this] {
        const int row = m_entityUi->colliderList->currentRow();
        if (row < 0 || row >= static_cast<int>(m_entity.profile().colliders.size())) return;
        auto collider = m_entity.profile().colliders[static_cast<std::size_t>(row)];
        if (collider.shape != EntityColliderShape::Polygon &&
            collider.shape != EntityColliderShape::Line) return;
        collider.points.push_back({0.f, 0.f});
        if (m_entity.setCollider(static_cast<std::size_t>(row), collider)) refreshEntity();
    });
    connect(m_entityUi->removeColliderVertexButton, &QPushButton::clicked, this, [this] {
        const int row = m_entityUi->colliderList->currentRow();
        const int vertex = m_entityUi->colliderVerticesTable->currentRow();
        if (row < 0 || vertex < 0 ||
            row >= static_cast<int>(m_entity.profile().colliders.size())) return;
        auto collider = m_entity.profile().colliders[static_cast<std::size_t>(row)];
        const std::size_t minimum = collider.shape == EntityColliderShape::Polygon ? 3u : 2u;
        if (collider.points.size() <= minimum ||
            vertex >= static_cast<int>(collider.points.size())) return;
        collider.points.erase(collider.points.begin() + vertex);
        if (m_entity.setCollider(static_cast<std::size_t>(row), collider)) refreshEntity();
    });
    connect(m_entityUi->addAdvancedColliderButton, &QPushButton::clicked, this, [this] {
        const int selection = m_entityUi->advancedColliderShapeComboBox->currentIndex();
        addCollider(selection == 0 ? EntityColliderShape::Polygon
            : selection == 1 ? EntityColliderShape::Line : EntityColliderShape::Point);
    });
    connect(m_entityUi->entityCustomPropertiesTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) { applyEntityMap(EntityMapKind::Property); });
    connect(m_entityUi->entitySoundsTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) { applyEntityMap(EntityMapKind::Sound); });
    connect(m_entityUi->entityEffectsTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) { applyEntityMap(EntityMapKind::Effect); });
    connect(m_entityUi->addEntityPropertyButton, &QPushButton::clicked,
            this, [this] { addEntityMapEntry(EntityMapKind::Property); });
    connect(m_entityUi->addEntitySoundButton, &QPushButton::clicked,
            this, [this] { addEntityMapEntry(EntityMapKind::Sound); });
    connect(m_entityUi->addEntityEffectButton, &QPushButton::clicked,
            this, [this] { addEntityMapEntry(EntityMapKind::Effect); });
    connect(m_entityUi->removeEntityPropertyButton, &QPushButton::clicked,
            this, [this] { removeEntityMapEntry(EntityMapKind::Property); });
    connect(m_entityUi->removeEntitySoundButton, &QPushButton::clicked,
            this, [this] { removeEntityMapEntry(EntityMapKind::Sound); });
    connect(m_entityUi->removeEntityEffectButton, &QPushButton::clicked,
            this, [this] { removeEntityMapEntry(EntityMapKind::Effect); });
    connect(m_entityScene, &QGraphicsScene::selectionChanged, this, [this] {
        for (auto* item : m_entityScene->selectedItems()) {
            bool ok = false;
            const int row = item->data(0).toInt(&ok);
            if (ok) {
                m_entityUi->colliderList->setCurrentRow(row);
                break;
            }
        }
    });

    connect(m_audioUi->openAudioButton, &QPushButton::clicked,
            this, [this] { chooseAudio(); });
    connect(m_audioUi->playAudioButton, &QPushButton::clicked, this, [this] {
        m_audioPreview.play();
        refreshAudio();
    });
    connect(m_audioUi->stopAudioButton, &QPushButton::clicked, this, [this] {
        m_audioPreview.stop();
        refreshAudio();
    });
    connect(m_audioUi->reverseAudioCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        std::string error;
        const bool changed = m_audioPreview.setReverse(enabled, &error);
        if (!changed) {
            const QSignalBlocker blocker(m_audioUi->reverseAudioCheck);
            m_audioUi->reverseAudioCheck->setChecked(!enabled);
            showError(QString::fromStdString(error));
        }
        refreshAudio();
    });
    connect(m_audioUi->newAudioBankButton, &QPushButton::clicked, this, [this] {
        m_audioBank.newBank();
        refreshAudioBank();
    });
    connect(m_audioUi->openAudioBankButton, &QPushButton::clicked,
            this, [this] { chooseAudioBank(); });
    connect(m_audioUi->saveAudioBankButton, &QPushButton::clicked,
            this, [this] { saveAudioBank(false); });
    connect(m_audioUi->saveAsAudioBankButton, &QPushButton::clicked,
            this, [this] { saveAudioBank(true); });
    connect(m_audioUi->addAudioBankEntryButton, &QPushButton::clicked,
            this, [this] { addAudioBankEntry(); });
    connect(m_audioUi->removeAudioBankEntryButton, &QPushButton::clicked, this, [this] {
        const int row = m_audioUi->audioBankEntryList->currentRow();
        if (row >= 0) {
            m_audioBank.removeEntry(static_cast<std::size_t>(row));
            refreshAudioBank();
        }
    });
    connect(m_audioUi->audioBankEntryList, &QListWidget::currentRowChanged,
            this, [this](int) { refreshAudioBankEntry(); });
    connect(m_audioUi->generateSynthAudioButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, tr("Generate synthesized WAV"), {},
            tr("WAV audio (*.wav)"));
        if (path.isEmpty()) return;
        std::string error;
        if (!m_audioBank.generateSynthWav(pathFromQString(path),
                m_audioUi->audioSynthWaveComboBox->currentIndex(),
                static_cast<float>(m_audioUi->audioSynthStartFrequencySpinBox->value()),
                static_cast<float>(m_audioUi->audioSynthEndFrequencySpinBox->value()),
                static_cast<float>(m_audioUi->audioSynthDurationSpinBox->value()),
                static_cast<float>(m_audioUi->audioSynthAmplitudeSpinBox->value()),
                static_cast<float>(m_audioUi->audioSynthDecaySpinBox->value()),
                m_audioUi->audioSynthAddToBankCheckBox->isChecked(), &error)) {
            showError(QString::fromStdString(error));
            return;
        }
        refreshAudioBank();
        m_audioUi->audioExportStatusLabel->setText(
            tr("Generated WAV: %1").arg(path));
    });
    connect(m_audioUi->previewAudioBankEntryButton, &QPushButton::clicked, this, [this] {
        const int row = m_audioUi->audioBankEntryList->currentRow();
        const auto& entries = m_audioBank.getDocument().entries;
        if (row < 0 || row >= static_cast<int>(entries.size())) return;
        const auto& entry = entries[static_cast<std::size_t>(row)];
        m_audioBank.playPreview(entry.id);
        m_audioUi->audioExportStatusLabel->setText(
            QString::fromStdString(m_audioBank.getStatus()));
    });
    connect(m_audioUi->exportAudioBankEntryButton, &QPushButton::clicked,
            this, [this] { exportAudioBankEntry(); });
    connect(m_audioUi->replaceAudioBankEntryButton, &QPushButton::clicked, this, [this] {
        const int row = m_audioUi->audioBankEntryList->currentRow();
        if (row < 0 ||
            row >= static_cast<int>(m_audioBank.getDocument().entries.size())) return;
        const QString path = QFileDialog::getSaveFileName(
            this, tr("Apply edits and replace bank source"), {},
            tr("WAV (*.wav);;OGG Vorbis (*.ogg);;FLAC (*.flac)"));
        if (path.isEmpty()) return;
        std::string error;
        if (!m_audioBank.applyAndReplaceEntry(static_cast<std::size_t>(row),
                pathFromQString(path), &error)) {
            showError(QString::fromStdString(error));
            return;
        }
        refreshAudioBank();
        m_audioUi->audioExportStatusLabel->setText(
            tr("Processed file replaces the selected bank reference: %1").arg(path));
    });
    for (auto* control : {m_audioUi->audioTrimStartSpinBox,
                          m_audioUi->audioTrimEndSpinBox,
                          m_audioUi->audioFadeInSpinBox,
                          m_audioUi->audioFadeOutSpinBox,
                          m_audioUi->audioGainSpinBox,
                          m_audioUi->audioVolumeSpinBox,
                          m_audioUi->audioPitchSpinBox,
                          m_audioUi->audioPanSpinBox}) {
        connect(control, &QDoubleSpinBox::editingFinished,
                this, [this] { applyAudioBankEntry(); });
    }
    connect(m_audioUi->audioEffectComboBox, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { applyAudioBankEntry(); });
    connect(m_audioUi->audioCategoryComboBox,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { applyAudioBankEntry(); });
    for (auto* control : {m_audioUi->audioLoopCheckBox,
                          m_audioUi->audioLoopPointsCheckBox}) {
        connect(control, &QCheckBox::toggled,
                this, [this] { applyAudioBankEntry(); });
    }
    for (auto* control : {m_audioUi->audioLoopStartSpinBox,
                          m_audioUi->audioLoopEndSpinBox,
                          m_audioUi->audioEffectMixSpinBox}) {
        connect(control, &QDoubleSpinBox::editingFinished,
                this, [this] { applyAudioBankEntry(); });
    }
    for (auto* control : {m_audioUi->audioReverseCheckBox,
                          m_audioUi->audioNormalizeCheckBox,
                          m_audioUi->audioBakePitchCheckBox,
                          m_audioUi->audioBakeEffectCheckBox}) {
        connect(control, &QCheckBox::toggled,
                this, [this] { applyAudioBankEntry(); });
    }
    m_waveform->setSeekHandler([this](float seconds) {
        m_audioPreview.seek(seconds);
        refreshAudio();
    });

    connect(m_particleUi->addParticlePresetButton, &QPushButton::clicked,
            this, [this] { addParticlePreset(); });
    connect(m_particleUi->addParticleEmitterButton, &QPushButton::clicked,
            this, [this] { addParticleEmitter(); });
    connect(m_particleUi->openParticleConfigButton, &QPushButton::clicked,
            this, [this] { openParticleConfig(); });
    connect(m_particleUi->saveParticleConfigButton, &QPushButton::clicked,
            this, [this] { saveParticleConfig(); });
    connect(m_particleUi->particleEmitterList, &QListWidget::currentRowChanged,
            this, [this](int) { refreshParticles(); });
    connect(m_particleUi->playParticleButton, &QPushButton::clicked, this, [this] {
        const auto name = selectedParticleEmitter();
        if (name.empty()) return;
        auto& emitter = m_particleSystem.getEmitter(name);
        emitter.active = true;
        emitter.paused = false;
        refreshParticles();
    });
    connect(m_particleUi->burstParticleButton, &QPushButton::clicked, this, [this] {
        const auto name = selectedParticleEmitter();
        if (name.empty()) return;
        auto& emitter = m_particleSystem.getEmitter(name);
        emitter.active = true;
        emitter.paused = false;
        m_particleSystem.burst(name, m_particleUi->particleBurstSpinBox->value());
        refreshParticles();
    });
    connect(m_particleUi->stopParticleButton, &QPushButton::clicked, this, [this] {
        const auto name = selectedParticleEmitter();
        if (name.empty()) return;
        m_particleSystem.stop(name);
        m_particleSystem.clearParticles(name);
        refreshParticles();
    });
    connect(m_particleUi->removeParticleEmitterButton, &QPushButton::clicked, this, [this] {
        const auto name = selectedParticleEmitter();
        if (name.empty()) return;
        m_particleSystem.removeEmitter(name);
        refreshParticles();
    });
    connect(m_particleUi->particleShapeComboBox, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { applyParticleProperties(); });
    connect(m_particleUi->particleEmitterShapeComboBox,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int) { applyParticleProperties(); });
    for (auto* control : {m_particleUi->particleRateSpinBox,
                          m_particleUi->particleStartSizeSpinBox,
                          m_particleUi->particleEndSizeSpinBox,
                          m_particleUi->particleMinSizeSpinBox,
                          m_particleUi->particleMaxSizeSpinBox,
                          m_particleUi->particleLifetimeMinSpinBox,
                          m_particleUi->particleLifetimeMaxSpinBox,
                          m_particleUi->particleSpeedMinSpinBox,
                          m_particleUi->particleSpeedMaxSpinBox,
                          m_particleUi->particleGravitySpinBox,
                          m_particleUi->particleSpreadSpinBox,
                          m_particleUi->particleDragSpinBox,
                          m_particleUi->particleTurbulenceSpinBox,
                          m_particleUi->particleRotationMinSpinBox,
                          m_particleUi->particleRotationMaxSpinBox,
                          m_particleUi->particleEmitterRadiusSpinBox,
                          m_particleUi->particleEmitterRingSpinBox,
                          m_particleUi->particleEmitterWidthSpinBox,
                          m_particleUi->particleEmitterHeightSpinBox,
                          m_particleUi->particleEmitterConeSpinBox}) {
        connect(control, &QDoubleSpinBox::editingFinished,
                this, [this] { applyParticleProperties(); });
    }
    connect(m_particleUi->particleMaxSpinBox, &QSpinBox::editingFinished,
            this, [this] { applyParticleProperties(); });
    connect(m_particleUi->particleBurstSpinBox, &QSpinBox::editingFinished,
            this, [this] { applyParticleProperties(); });
    for (auto* control : {m_particleUi->particleGlowCheckBox,
                          m_particleUi->particleTrailCheckBox,
                          m_particleUi->particleFadeCheckBox,
                          m_particleUi->particleSizeRandomCheckBox,
                          m_particleUi->particleRotateCheckBox,
                          m_particleUi->particleRadialDirectionCheckBox,
                          m_particleUi->particleAlignDirectionCheckBox,
                          m_particleUi->particleColorRandomCheckBox}) {
        connect(control, &QCheckBox::toggled,
                this, [this] { applyParticleProperties(); });
    }
    const auto chooseParticleColor = [this](QPushButton* button, bool startColor) {
        const auto name = selectedParticleEmitter();
        if (name.empty()) return;
        const auto& config = m_particleSystem.getConfig(name);
        const auto& engineColor = startColor ? config.startColor : config.endColor;
        const QColor initial(engineColor.r, engineColor.g, engineColor.b, engineColor.a);
        const QColor chosen = QColorDialog::getColor(
            initial, this, tr("Choisir la couleur de particule"),
            QColorDialog::ShowAlphaChannel);
        if (!chosen.isValid()) return;
        button->setProperty("particleColor", chosen);
        button->setStyleSheet(QStringLiteral("background-color: %1;")
                                  .arg(chosen.name(QColor::HexArgb)));
        applyParticleProperties();
    };
    connect(m_particleUi->particleStartColorButton, &QPushButton::clicked,
            this, [this, chooseParticleColor] {
                chooseParticleColor(m_particleUi->particleStartColorButton, true);
            });
    connect(m_particleUi->particleEndColorButton, &QPushButton::clicked,
            this, [this, chooseParticleColor] {
                chooseParticleColor(m_particleUi->particleEndColorButton, false);
            });

    connect(m_dataStudioUi->newDataDocumentButton, &QPushButton::clicked,
            this, [this] { newDataStudioDocument(); });
    connect(m_dataStudioUi->openDataDocumentButton, &QPushButton::clicked,
            this, [this] { openDataStudioDocument(); });
    connect(m_dataStudioUi->saveDataDocumentButton, &QPushButton::clicked,
            this, [this] { saveDataStudioDocument(false); });
    connect(m_dataStudioUi->saveAsDataDocumentButton, &QPushButton::clicked,
            this, [this] { saveDataStudioDocument(true); });
    connect(m_dataStudioUi->customPackList, &QListWidget::currentRowChanged,
            this, [this](int) { refreshDataStudio(); });
    connect(m_dataStudioUi->addCustomPackButton, &QPushButton::clicked,
            this, [this] {
                win::tools::DSCustomPack pack;
                int suffix = 1;
                do {
                    pack.id = "custom_" + std::to_string(suffix++);
                } while (std::any_of(m_dataStudioDocument.customPacks.begin(),
                                     m_dataStudioDocument.customPacks.end(),
                    [&pack](const auto& existing) { return existing.id == pack.id; }));
                m_dataStudioDocument.customPacks.push_back(std::move(pack));
                m_dataStudioDirty = true;
                refreshDataStudio();
                m_dataStudioUi->customPackList->setCurrentRow(
                    static_cast<int>(m_dataStudioDocument.customPacks.size()) - 1);
            });
    connect(m_dataStudioUi->removeCustomPackButton, &QPushButton::clicked,
            this, [this] {
                const int row = m_dataStudioUi->customPackList->currentRow();
                if (row < 0 || row >= static_cast<int>(m_dataStudioDocument.customPacks.size())) return;
                m_dataStudioDocument.customPacks.erase(
                    m_dataStudioDocument.customPacks.begin() + row);
                m_dataStudioDirty = true;
                refreshDataStudio();
            });
    connect(m_dataStudioUi->dataDocumentNameEdit, &QLineEdit::editingFinished,
            this, [this] {
                const auto name = m_dataStudioUi->dataDocumentNameEdit->text().trimmed();
                if (name.isEmpty()) {
                    showError(tr("Le nom du document ne peut pas être vide."));
                    refreshDataStudio();
                    return;
                }
                m_dataStudioDocument.name = name.toStdString();
                m_dataStudioDirty = true;
                refreshDataStudio();
            });
    connect(m_dataStudioUi->customPackIdEdit, &QLineEdit::editingFinished,
            this, [this] { applyDataStudioPackProperties(); });
    connect(m_dataStudioUi->customPackCategoryEdit, &QLineEdit::editingFinished,
            this, [this] { applyDataStudioPackProperties(); });
    connect(m_dataStudioUi->stringValuesTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) { applyDataStudioValues(0); });
    connect(m_dataStudioUi->floatValuesTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) { applyDataStudioValues(1); });
    connect(m_dataStudioUi->intValuesTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) { applyDataStudioValues(2); });
    connect(m_dataStudioUi->addStringValueButton, &QPushButton::clicked,
            this, [this] { addDataStudioValue(0); });
    connect(m_dataStudioUi->addFloatValueButton, &QPushButton::clicked,
            this, [this] { addDataStudioValue(1); });
    connect(m_dataStudioUi->addIntValueButton, &QPushButton::clicked,
            this, [this] { addDataStudioValue(2); });
    connect(m_dataStudioUi->removeStringValueButton, &QPushButton::clicked,
            this, [this] { removeDataStudioValue(0); });
    connect(m_dataStudioUi->removeFloatValueButton, &QPushButton::clicked,
            this, [this] { removeDataStudioValue(1); });
    connect(m_dataStudioUi->removeIntValueButton, &QPushButton::clicked,
            this, [this] { removeDataStudioValue(2); });

    connect(ui->fightingCharacterNavButton, &QPushButton::clicked,
            this, [this] { navigateTo("fighter"); });
    connect(ui->gameDataNavButton, &QPushButton::clicked,
            this, [this] { navigateTo("gameData"); });
    connect(m_gameDataUi->newGameDataDocumentButton, &QPushButton::clicked,
            this, [this] { newDataStudioDocument(); });
    connect(m_gameDataUi->openGameDataDocumentButton, &QPushButton::clicked,
            this, [this] { openDataStudioDocument(); });
    connect(m_gameDataUi->saveGameDataDocumentButton, &QPushButton::clicked,
            this, [this] { saveDataStudioDocument(false); });
    connect(m_gameDataUi->saveAsGameDataDocumentButton, &QPushButton::clicked,
            this, [this] { saveDataStudioDocument(true); });
    for (int kind = 0; kind < 6; ++kind) {
        QListWidget* list = kind == 0 ? m_gameDataUi->dialogueObjectList
            : kind == 1 ? m_gameDataUi->questObjectList
            : kind == 2 ? m_gameDataUi->achievementObjectList
            : kind == 3 ? m_gameDataUi->transitionObjectList
            : kind == 4 ? m_gameDataUi->lightNovelCharacterList
                        : m_gameDataUi->lightNovelSceneList;
        connect(list, &QListWidget::currentRowChanged, this,
                [this, kind](int) { refreshGameDataPage(kind); });
    }
    connect(m_gameDataUi->addDialogueObjectButton, &QPushButton::clicked,
            this, [this] { addGameDataObject(0); });
    connect(m_gameDataUi->addQuestObjectButton, &QPushButton::clicked,
            this, [this] { addGameDataObject(1); });
    connect(m_gameDataUi->addAchievementObjectButton, &QPushButton::clicked,
            this, [this] { addGameDataObject(2); });
    connect(m_gameDataUi->addTransitionObjectButton, &QPushButton::clicked,
            this, [this] { addGameDataObject(3); });
    connect(m_gameDataUi->addLightNovelCharacterButton, &QPushButton::clicked,
            this, [this] { addGameDataObject(4); });
    connect(m_gameDataUi->addLightNovelSceneButton, &QPushButton::clicked,
            this, [this] { addGameDataObject(5); });
    connect(m_gameDataUi->removeDialogueObjectButton, &QPushButton::clicked,
            this, [this] { removeGameDataObject(0); });
    connect(m_gameDataUi->removeQuestObjectButton, &QPushButton::clicked,
            this, [this] { removeGameDataObject(1); });
    connect(m_gameDataUi->removeAchievementObjectButton, &QPushButton::clicked,
            this, [this] { removeGameDataObject(2); });
    connect(m_gameDataUi->removeTransitionObjectButton, &QPushButton::clicked,
            this, [this] { removeGameDataObject(3); });
    connect(m_gameDataUi->removeLightNovelCharacterButton, &QPushButton::clicked,
            this, [this] { removeGameDataObject(4); });
    connect(m_gameDataUi->removeLightNovelSceneButton, &QPushButton::clicked,
            this, [this] { removeGameDataObject(5); });
    connect(m_gameDataUi->applyDialogueJsonButton, &QPushButton::clicked,
            this, [this] { applyGameDataJson(0); });
    connect(m_gameDataUi->applyQuestJsonButton, &QPushButton::clicked,
            this, [this] { applyGameDataJson(1); });
    connect(m_gameDataUi->applyAchievementJsonButton, &QPushButton::clicked,
            this, [this] { applyGameDataJson(2); });
    connect(m_gameDataUi->applyTransitionJsonButton, &QPushButton::clicked,
            this, [this] { applyGameDataJson(3); });
    connect(m_gameDataUi->applyLightNovelCharacterJsonButton, &QPushButton::clicked,
            this, [this] { applyGameDataJson(4); });
    connect(m_gameDataUi->applyLightNovelSceneJsonButton, &QPushButton::clicked,
            this, [this] { applyGameDataJson(5); });
    connect(m_fighterUi->newFighterButton, &QPushButton::clicked,
            this, [this] { newFighterCharacter(); });
    connect(m_fighterUi->openFighterButton, &QPushButton::clicked,
            this, [this] { chooseFighterCharacter(); });
    connect(m_fighterUi->saveFighterButton, &QPushButton::clicked,
            this, [this] { saveFighterCharacter(false); });
    connect(m_fighterUi->saveAsFighterButton, &QPushButton::clicked,
            this, [this] { saveFighterCharacter(true); });
    connect(m_fighterUi->applyFighterAdvancedJsonButton, &QPushButton::clicked,
            this, [this] { applyFighterAdvancedJson(); });
    connect(m_fighterUi->addFighterMoveButton, &QPushButton::clicked, this, [this] {
        const auto id = m_fighterCharacter.addMove();
        refreshFighterCharacter();
        for (int row = 0; row < m_fighterUi->fighterMoveList->count(); ++row) {
            if (m_fighterUi->fighterMoveList->item(row)->data(Qt::UserRole).toString() ==
                QString::fromStdString(id)) {
                m_fighterUi->fighterMoveList->setCurrentRow(row);
                break;
            }
        }
    });
    connect(m_fighterUi->removeFighterMoveButton, &QPushButton::clicked, this, [this] {
        const auto id = selectedFighterMove();
        if (!id.empty() && m_fighterCharacter.removeMove(id))
            refreshFighterCharacter();
    });
    connect(m_fighterUi->fighterMoveList, &QListWidget::currentRowChanged,
            this, [this](int) { refreshFighterCharacter(); });
    connect(m_fighterUi->fighterFrameSlider, &QSlider::valueChanged,
            this, [this](int) { refreshFighterPreview(); });
    const auto applyMove = [this] { applyFighterMove(); };
    for (auto* control : {m_fighterUi->fighterMoveNameEdit,
                          m_fighterUi->fighterMoveCategoryEdit,
                          m_fighterUi->fighterMoveAnimationEdit,
                          m_fighterUi->fighterMoveCancelEdit,
                          m_fighterUi->fighterStartSoundEdit,
                          m_fighterUi->fighterHitSoundEdit,
                          m_fighterUi->fighterStartEffectEdit,
                          m_fighterUi->fighterHitEffectEdit}) {
        connect(control, &QLineEdit::editingFinished, this, applyMove);
    }
    for (auto* control : {m_fighterUi->fighterTotalFramesSpinBox,
                          m_fighterUi->fighterStartupFramesSpinBox,
                          m_fighterUi->fighterActiveFramesSpinBox,
                          m_fighterUi->fighterRecoveryFramesSpinBox,
                          m_fighterUi->fighterDamageSpinBox,
                          m_fighterUi->fighterStunSpinBox}) {
        connect(control, &QSpinBox::editingFinished, this, applyMove);
    }
    connect(m_fighterUi->fighterCanCancelCheckBox, &QCheckBox::toggled,
            this, applyMove);
    for (auto* control : {m_fighterUi->fighterIdEdit,
                          m_fighterUi->fighterNameEdit,
                          m_fighterUi->fighterDisplayNameEdit,
                          m_fighterUi->fighterAuthorEdit,
                          m_fighterUi->fighterSpriteSheetEdit}) {
        connect(control, &QLineEdit::editingFinished,
                this, [this] { applyFighterIdentity(); });
    }
    connect(m_fighterUi->fighterDescriptionEdit, &QPlainTextEdit::textChanged,
            this, [this] { applyFighterIdentity(); });
    for (auto* control : {m_fighterUi->fighterHealthSpinBox}) {
        connect(control, &QSpinBox::editingFinished,
                this, [this] { applyFighterIdentity(); });
    }
    for (auto* control : {m_fighterUi->fighterWalkSpeedSpinBox,
                          m_fighterUi->fighterJumpSpeedSpinBox,
                          m_fighterUi->fighterGravitySpinBox}) {
        connect(control, &QDoubleSpinBox::editingFinished,
                this, [this] { applyFighterIdentity(); });
    }
    connect(m_fighterUi->addFighterHitboxButton, &QPushButton::clicked,
            this, [this] { addFighterCollider(win::Fighting::HitboxType::Hitbox); });
    connect(m_fighterUi->addFighterHurtboxButton, &QPushButton::clicked,
            this, [this] { addFighterCollider(win::Fighting::HitboxType::Hurtbox); });
    connect(m_fighterUi->addFighterPushboxButton, &QPushButton::clicked,
            this, [this] { addFighterCollider(win::Fighting::HitboxType::Pushbox); });
    connect(m_fighterUi->removeFighterHitboxButton, &QPushButton::clicked,
            this, [this] { removeFighterCollider(win::Fighting::HitboxType::Hitbox); });
    connect(m_fighterUi->removeFighterHurtboxButton, &QPushButton::clicked,
            this, [this] { removeFighterCollider(win::Fighting::HitboxType::Hurtbox); });
    connect(m_fighterUi->removeFighterPushboxButton, &QPushButton::clicked,
            this, [this] { removeFighterCollider(win::Fighting::HitboxType::Pushbox); });
    connect(m_fighterUi->fighterHitboxTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) {
                applyFighterColliders(win::Fighting::HitboxType::Hitbox);
            });
    connect(m_fighterUi->fighterHurtboxTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) {
                applyFighterColliders(win::Fighting::HitboxType::Hurtbox);
            });
    connect(m_fighterUi->fighterPushboxTable, &QTableWidget::itemChanged,
            this, [this](QTableWidgetItem*) {
                applyFighterColliders(win::Fighting::HitboxType::Pushbox);
            });
    newFighterCharacter();
}

QString WinToolsMainWindow::currentPageName() const {
    const QWidget* current = ui->workspaceStack->currentWidget();
    if (current == m_homePage) return "home";
    if (current == m_animationPage) return "animation";
    if (current == m_levelPage) return "level";
    if (current == m_entityPage) return "entity";
    if (current == m_audioPage) return "audio";
    if (current == m_particlePage) return "particles";
    if (current == m_dataStudioPage) return "data";
    if (current == m_fighterPage) return "fighter";
    if (current == m_gameDataPage) return "gameData";
    return {};
}

void WinToolsMainWindow::navigateTo(const QString& pageName) {
    if (pageName == "home") {
        ui->workspaceStack->setCurrentWidget(m_homePage);
    } else if (pageName == "animation") {
        ui->workspaceStack->setCurrentWidget(m_animationPage);
    } else if (pageName == "level") {
        ui->workspaceStack->setCurrentWidget(m_levelPage);
    } else if (pageName == "entity") {
        ui->workspaceStack->setCurrentWidget(m_entityPage);
        refreshEntity();
    } else if (pageName == "audio") {
        ui->workspaceStack->setCurrentWidget(m_audioPage);
        refreshAudio();
        refreshAudioBank();
    } else if (pageName == "particles") {
        ui->workspaceStack->setCurrentWidget(m_particlePage);
        refreshParticles();
    } else if (pageName == "data") {
        ui->workspaceStack->setCurrentWidget(m_dataStudioPage);
        refreshDataStudio();
    } else if (pageName == "fighter") {
        ui->workspaceStack->setCurrentWidget(m_fighterPage);
        refreshFighterCharacter();
    } else if (pageName == "gameData") {
        ui->workspaceStack->setCurrentWidget(m_gameDataPage);
        for (int kind = 0; kind < 6; ++kind) refreshGameDataPage(kind);
    }
}

void WinToolsMainWindow::showAnimation() {
    refreshAnimation();
    navigateTo("animation");
}

void WinToolsMainWindow::refreshAnimation() {
    const auto& document = m_animation.document();
    {
        const QSignalBlocker blocker(m_animationUi->frameList);
        m_animationUi->frameList->clear();
        for (std::size_t i = 0; i < document.frames.size(); ++i) {
            const auto& frame = document.frames[i];
            const QString title = QStringLiteral("%1  ·  %2 ms")
                .arg(QString::fromStdString(frame.name.empty()
                    ? "Frame " + std::to_string(i + 1) : frame.name))
                .arg(frame.duration * 1000.f, 0, 'f', 0);
            m_animationUi->frameList->addItem(title);
        }
        m_animationUi->frameList->setCurrentRow(m_animation.selectedFrame());
    }
    {
        const QSignalBlocker blocker(m_animationUi->clipNameEdit);
        m_animationUi->clipNameEdit->setText(QString::fromStdString(document.clipName));
    }
    const int selected = m_animation.selectedFrame();
    {
        const QSignalBlocker timelineBlocker(m_animationUi->animationTimelineSlider);
        const bool hasFrames = !document.frames.empty();
        m_animationUi->animationTimelineSlider->setEnabled(hasFrames);
        m_animationUi->animationTimelineSlider->setMaximum(
            std::max(0, static_cast<int>(document.frames.size()) - 1));
        m_animationUi->animationTimelineSlider->setValue(std::max(0, selected));
    }
    {
        const QSignalBlocker blocker(m_animationUi->frameDurationSpinBox);
        const bool hasSelection = selected >= 0 &&
            selected < static_cast<int>(document.frames.size());
        m_animationUi->frameDurationSpinBox->setEnabled(hasSelection);
        m_animationUi->framePropertiesGroup->setEnabled(hasSelection);
        if (hasSelection) {
            m_animationUi->frameDurationSpinBox->setValue(
                document.frames[static_cast<std::size_t>(selected)].duration);
        }
    }
    const bool hasFrame = selected >= 0 &&
        selected < static_cast<int>(document.frames.size());
    if (hasFrame) {
        const auto& frame = document.frames[static_cast<std::size_t>(selected)];
        const QSignalBlocker nameBlocker(m_animationUi->frameNameEdit);
        const QSignalBlocker xBlocker(m_animationUi->frameXSpinBox);
        const QSignalBlocker yBlocker(m_animationUi->frameYSpinBox);
        const QSignalBlocker widthBlocker(m_animationUi->frameWidthSpinBox);
        const QSignalBlocker heightBlocker(m_animationUi->frameHeightSpinBox);
        const QSignalBlocker pivotXBlocker(m_animationUi->framePivotXSpinBox);
        const QSignalBlocker pivotYBlocker(m_animationUi->framePivotYSpinBox);
        m_animationUi->frameNameEdit->setText(QString::fromStdString(frame.name));
        m_animationUi->frameXSpinBox->setValue(frame.rect.position.x);
        m_animationUi->frameYSpinBox->setValue(frame.rect.position.y);
        m_animationUi->frameWidthSpinBox->setValue(frame.rect.size.x);
        m_animationUi->frameHeightSpinBox->setValue(frame.rect.size.y);
        m_animationUi->framePivotXSpinBox->setValue(frame.pivot.x);
        m_animationUi->framePivotYSpinBox->setValue(frame.pivot.y);
    }
    m_animationUi->removeFrameButton->setEnabled(selected >= 0);
    m_animationUi->spriteSheetLabel->setText(document.spriteSheet.empty()
        ? tr("Aucune spritesheet")
        : pathLabel(m_animation.resolveSpriteSheet()));
    m_animationUi->animationStatusLabel->setText(
        tr("%1 frame(s)%2")
            .arg(document.frames.size())
            .arg(m_animation.isDirty() ? tr(" — modifications non enregistrées") : QString{}));

    m_animationScene->clear();
    const auto sheetPath = m_animation.resolveSpriteSheet();
    const auto encodedSheetPath = sheetPath.u8string();
    QPixmap sheet(QString::fromUtf8(encodedSheetPath.c_str()));
    if (sheet.isNull()) {
        auto* message = m_animationScene->addText(
            document.frames.empty()
                ? tr("Clip vide — ajoutez une image pour créer sa première frame.")
                : tr("Spritesheet introuvable — vérifiez le chemin du document."));
        message->setDefaultTextColor(QColor(192, 202, 216));
        m_animationScene->setSceneRect(-160, -100, 320, 200);
        m_animationView->resetCamera();
        return;
    }
    const QRect sourceRect = selected >= 0 &&
        selected < static_cast<int>(document.frames.size())
        ? QRect(document.frames[static_cast<std::size_t>(selected)].rect.position.x,
                document.frames[static_cast<std::size_t>(selected)].rect.position.y,
                document.frames[static_cast<std::size_t>(selected)].rect.size.x,
                document.frames[static_cast<std::size_t>(selected)].rect.size.y)
        : sheet.rect();
    if (m_showOnionSkin && hasFrame && document.frames.size() > 1) {
        const std::size_t previous = (static_cast<std::size_t>(selected) +
            document.frames.size() - 1) % document.frames.size();
        const auto& previousFrame = document.frames[previous];
        auto* onion = m_animationScene->addPixmap(sheet.copy(QRect(
            previousFrame.rect.position.x, previousFrame.rect.position.y,
            previousFrame.rect.size.x, previousFrame.rect.size.y)));
        onion->setOpacity(0.28);
        onion->setPos(-previousFrame.rect.size.x - 12, 0);
        onion->setData(0, "onion-skin");
    }
    auto* pixmapItem = m_animationScene->addPixmap(sheet.copy(sourceRect));
    pixmapItem->setTransformationMode(Qt::FastTransformation);
    QPointF pivotPosition;
    if (hasFrame) {
        const auto& pivot = document.frames[static_cast<std::size_t>(selected)].pivot;
        pivotPosition = {pivot.x * sourceRect.width(), pivot.y * sourceRect.height()};
    }
    auto* pivotItem = m_animationScene->addEllipse(-4, -4, 8, 8,
        QPen(QColor(255, 190, 85), 1.5), QBrush(QColor(255, 190, 85)));
    pivotItem->setPos(pivotPosition);
    const QRectF imageBounds = pixmapItem->boundingRect();
    const QRectF pivotBounds(pivotPosition.x() - 8, pivotPosition.y() - 8, 16, 16);
    const QRectF previewBounds = imageBounds.united(pivotBounds);
    m_animationScene->setSceneRect(previewBounds.adjusted(-64, -64, 64, 64));
    m_animationView->fitInView(previewBounds.adjusted(-16, -16, 16, 16),
                               Qt::KeepAspectRatio);
}

void WinToolsMainWindow::cutAnimationSpritesheet() {
    auto config = m_animation.document().cutterConfig;
    config.frameWidth = m_animationUi->cutterFrameWidthSpinBox->value();
    config.frameHeight = m_animationUi->cutterFrameHeightSpinBox->value();
    config.cols = m_animationUi->cutterColumnsSpinBox->value();
    config.rows = m_animationUi->cutterRowsSpinBox->value();
    config.mode = static_cast<SpriteSheetCutterConfig::CutMode>(
        m_animationUi->cutterModeComboBox->currentIndex());
    std::string error;
    if (!m_animation.cutSpritesheet(config, 1.f / 12.f, &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshAnimation();
    setStatus(tr("Spritesheet découpée : %1 frame(s).")
                  .arg(m_animation.document().frames.size()));
}

void WinToolsMainWindow::selectAnimationFrame(int index) {
    m_animation.setSelectedFrame(index);
    m_animationUi->frameList->setCurrentRow(index);
    refreshAnimation();
}

void WinToolsMainWindow::toggleAnimationPlayback() {
    if (m_animationPlaying) {
        m_animationPlaying = false;
        m_animationTimer->stop();
        m_animationUi->playAnimationButton->setText(tr("Lire"));
        return;
    }
    if (m_animation.document().frames.size() < 2) {
        setStatus(tr("La lecture nécessite au moins deux frames."));
        return;
    }
    m_animationPlaying = true;
    m_animationUi->playAnimationButton->setText(tr("Pause"));
    const int row = std::max(0, m_animation.selectedFrame());
    m_animationTimer->start(std::max(1, static_cast<int>(
        m_animation.document().frames[static_cast<std::size_t>(row)].duration * 1000.f)));
}

void WinToolsMainWindow::chooseAnimation() {
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Ouvrir une animation WinTools"), {},
        tr("WinTools animations (*.anim.json *.wta.json *.json);;Tous les fichiers (*.*)"));
    if (file.isEmpty()) return;
    std::string error;
    if (!m_animation.open(pathFromQString(file), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshAnimation();
    navigateTo("animation");
}

void WinToolsMainWindow::saveAnimation(bool saveAs) {
    if (!saveAs && !m_animation.path().empty()) {
        std::string error;
        if (!m_animation.save(&error)) {
            showError(QString::fromStdString(error));
            return;
        }
        refreshAnimation();
        setStatus(tr("Animation enregistrée."));
        return;
    }
    const QString file = QFileDialog::getSaveFileName(
        this, tr("Enregistrer l’animation"), {},
        tr("Animation WinTools (*.anim.json);;JSON (*.json)"));
    if (file.isEmpty()) return;
    std::string error;
    if (!m_animation.saveAs(pathFromQString(file), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshAnimation();
    setStatus(tr("Animation enregistrée : %1").arg(file));
}

void WinToolsMainWindow::addFrame() {
    std::filesystem::path sheetPath = m_animation.resolveSpriteSheet();
    if (sheetPath.empty() || !std::filesystem::exists(sheetPath)) {
        const QString file = QFileDialog::getOpenFileName(
            this, tr("Choisir la spritesheet de l’animation"), {},
            tr("Images (*.png *.bmp *.jpg *.jpeg *.tga);;Tous les fichiers (*.*)"));
        if (file.isEmpty()) return;
        sheetPath = pathFromQString(file);
    }
    std::string error;
    if (!m_animation.addFrameFromSheet(sheetPath, &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshAnimation();
    setStatus(tr("Frame ajoutée. Utilisez Supprimer pour retirer la sélection."));
}

void WinToolsMainWindow::removeSelectedFrame() {
    const int row = m_animation.selectedFrame();
    if (row < 0 || !m_animation.removeFrame(static_cast<std::size_t>(row))) {
        return;
    }
    refreshAnimation();
    setStatus(tr("Frame supprimée."));
}

void WinToolsMainWindow::chooseMap() {
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Ouvrir une carte créée dans Tiled"), {},
        tr("Tiled maps (*.tmx);;Tous les fichiers (*.*)"));
    if (file.isEmpty()) return;
    std::string error;
    if (!m_level.load(pathFromQString(file), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshLevel();
    navigateTo("level");
}

void WinToolsMainWindow::saveMap() {
    syncEntityPositions();
    std::string error;
    if (!m_level.save(&error)) {
        showError(QString::fromStdString(error));
        return;
    }
    setStatus(tr("Les entités runtime ont été enregistrées dans la couche WinEngine du fichier TMX."));
}

void WinToolsMainWindow::addEntity() {
    if (!m_level.isLoaded()) {
        showError(tr("Ouvrez d’abord une carte .tmx créée dans Tiled."));
        return;
    }
    const auto count = m_level.getRuntimeEntities().size() + 1;
    std::string error;
    if (!m_level.addEntity("Entity " + std::to_string(count), "entity",
                           {32.f, 32.f}, &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshLevel();
    m_levelUi->entityList->setCurrentRow(
        static_cast<int>(m_level.getRuntimeEntities().size()) - 1);
}

void WinToolsMainWindow::removeSelectedEntity() {
    const int row = m_levelUi->entityList->currentRow();
    if (row < 0 || !m_level.removeEntity(static_cast<std::size_t>(row))) {
        return;
    }
    refreshLevel();
}

void WinToolsMainWindow::refreshLevel() {
    const int selectedRow = m_levelUi->entityList->currentRow();
    m_levelScene->clear();
    m_levelUi->entityList->clear();
    if (!m_level.isLoaded()) {
        m_levelUi->levelMapLabel->setText(tr("Aucune carte chargée — édition des tuiles dans Tiled."));
        m_levelUi->levelStatusLabel->setText(tr("Chargez un fichier .tmx créé dans Tiled."));
        refreshEntityProperties();
        return;
    }
    const auto tileSize = m_level.getMap().getTileSize();
    const auto tileCount = m_level.getMap().getTileCount();
    const qreal mapWidth = std::max<qreal>(tileSize.x * tileCount.x, 640);
    const qreal mapHeight = std::max<qreal>(tileSize.y * tileCount.y, 480);
    m_levelScene->setSceneRect(0, 0, mapWidth, mapHeight);
    auto* border = m_levelScene->addRect(QRectF(0, 0, mapWidth, mapHeight),
        QPen(QColor(90, 151, 196), 2), QBrush(Qt::NoBrush));
    border->setZValue(-10);
    const auto& entities = m_level.getRuntimeEntities();
    for (std::size_t index = 0; index < entities.size(); ++index) {
        const auto& entity = entities[index];
        auto* marker = m_levelScene->addRect(
            QRectF(0, 0, 14, 14), QPen(QColor(252, 166, 75), 2),
            QBrush(QColor(252, 166, 75, 120)));
        marker->setPos(entity.position.x - 7.f, entity.position.y - 7.f);
        marker->setFlag(QGraphicsItem::ItemIsMovable);
        marker->setFlag(QGraphicsItem::ItemIsSelectable);
        marker->setData(0, static_cast<int>(index));
        const std::string entityType = entity.getProperty(
            TiledRuntimeObjects::EntityTypeProperty, entity.type);
        marker->setToolTip(QString::fromStdString(entity.name + " (" + entityType + ")"));
        m_levelUi->entityList->addItem(
            QStringLiteral("%1  ·  (%2, %3)")
                .arg(QString::fromStdString(entity.name))
                .arg(entity.position.x, 0, 'f', 1)
                .arg(entity.position.y, 0, 'f', 1));
    }
    if (!entities.empty()) {
        m_levelUi->entityList->setCurrentRow(
            std::clamp(selectedRow, 0, static_cast<int>(entities.size()) - 1));
    }
    refreshEntityProperties();
    m_levelView->fitInView(m_levelScene->sceneRect(), Qt::KeepAspectRatio);
    m_levelUi->levelMapLabel->setText(
        tr("%1 — %2 × %3 tiles à %4 × %5 px")
            .arg(pathLabel(m_level.getPath()))
            .arg(tileCount.x).arg(tileCount.y)
            .arg(tileSize.x).arg(tileSize.y));
    m_levelUi->levelStatusLabel->setText(
        tr("%1 entité(s) runtime. Déplacez les repères puis enregistrez. Les tuiles restent éditées dans Tiled.")
            .arg(entities.size()));
}

void WinToolsMainWindow::refreshEntityProperties() {
    const int row = m_levelUi->entityList->currentRow();
    const auto& entities = m_level.getRuntimeEntities();
    const bool selected = row >= 0 && row < static_cast<int>(entities.size());
    m_levelUi->entityPropertiesGroup->setEnabled(selected);
    if (!selected) return;
    const auto& entity = entities[static_cast<std::size_t>(row)];
    const QSignalBlocker nameBlocker(m_levelUi->entityNameEdit);
    const QSignalBlocker typeBlocker(m_levelUi->entityTypeEdit);
    m_levelUi->entityNameEdit->setText(QString::fromStdString(entity.name));
    m_levelUi->entityTypeEdit->setText(QString::fromStdString(
        entity.getProperty(TiledRuntimeObjects::EntityTypeProperty, entity.type)));
}

void WinToolsMainWindow::syncEntityPositions() {
    if (!m_levelScene) return;
    for (auto* item : m_levelScene->items()) {
        bool ok = false;
        const int index = item->data(0).toInt(&ok);
        if (!ok) continue;
        m_level.setEntityPosition(static_cast<std::size_t>(index),
            {static_cast<float>(item->pos().x() + 7.0),
             static_cast<float>(item->pos().y() + 7.0)});
    }
}

void WinToolsMainWindow::chooseEntity() {
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Ouvrir un profil d’entité"), {},
        tr("Profils WinTools (*.wtentity.json);;JSON (*.json)"));
    if (file.isEmpty()) return;
    std::string error;
    if (!m_entity.open(pathFromQString(file), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshEntity();
    navigateTo("entity");
    setStatus(tr("Profil d’entité chargé."));
}

void WinToolsMainWindow::saveEntity(bool saveAs) {
    if (!saveAs && !m_entity.path().empty()) {
        std::string error;
        if (!m_entity.save(&error)) {
            showError(QString::fromStdString(error));
            return;
        }
        refreshEntity();
        setStatus(tr("Profil d’entité enregistré."));
        return;
    }
    const QString file = QFileDialog::getSaveFileName(
        this, tr("Enregistrer le profil d’entité"), {},
        tr("Profil WinTools (*.wtentity.json);;JSON (*.json)"));
    if (file.isEmpty()) return;
    std::string error;
    if (!m_entity.saveAs(pathFromQString(file), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshEntity();
    setStatus(tr("Profil d’entité enregistré : %1").arg(file));
}

void WinToolsMainWindow::refreshEntity() {
    const auto& profile = m_entity.profile();
    const QSignalBlocker nameBlocker(m_entityUi->entityProfileNameEdit);
    m_entityUi->entityProfileNameEdit->setText(QString::fromStdString(profile.name));
    const QSignalBlocker animationProjectBlocker(m_entityUi->entityAnimationProjectEdit);
    const QSignalBlocker defaultClipBlocker(m_entityUi->entityDefaultClipEdit);
    const QSignalBlocker fighterBlocker(m_entityUi->entityFightingCharacterEdit);
    m_entityUi->entityAnimationProjectEdit->setText(
        QString::fromStdString(profile.animationProject));
    m_entityUi->entityDefaultClipEdit->setText(
        QString::fromStdString(profile.defaultClip));
    m_entityUi->entityFightingCharacterEdit->setText(
        QString::fromStdString(profile.fightingCharacter));
    static const std::array<std::string, 6> archetypes{
        "prop", "npc", "enemy_platformer", "pickup_chest", "platform", "trigger_zone"};
    const auto archetypeIt = profile.properties.find("archetype");
    const int archetypeIndex = archetypeIt == profile.properties.end() ? -1
        : static_cast<int>(std::distance(archetypes.begin(),
              std::find(archetypes.begin(), archetypes.end(), archetypeIt->second)));
    const QSignalBlocker archetypeBlocker(m_entityUi->entityArchetypeComboBox);
    m_entityUi->entityArchetypeComboBox->setCurrentIndex(archetypeIndex);
    const auto fillStringMap = [](QTableWidget* table,
                                  const std::map<std::string, std::string>& values) {
        const QSignalBlocker blocker(table);
        table->setRowCount(static_cast<int>(values.size()));
        int row = 0;
        for (const auto& [key, value] : values) {
            table->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(key)));
            table->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(value)));
            ++row;
        }
    };
    fillStringMap(m_entityUi->entityCustomPropertiesTable, profile.properties);
    fillStringMap(m_entityUi->entitySoundsTable, profile.sounds);
    fillStringMap(m_entityUi->entityEffectsTable, profile.effects);
    const int selected = m_entityUi->colliderList->currentRow();
    {
        const QSignalBlocker listBlocker(m_entityUi->colliderList);
        m_entityUi->colliderList->clear();
        for (const auto& collider : profile.colliders) {
            m_entityUi->colliderList->addItem(
                QStringLiteral("%1 · %2")
                    .arg(QString::fromStdString(collider.name))
                    .arg(QString::fromLatin1(EntityCollider::shapeName(collider.shape))));
        }
        if (!profile.colliders.empty()) {
            m_entityUi->colliderList->setCurrentRow(
                selected >= 0 && selected < static_cast<int>(profile.colliders.size())
                    ? selected : 0);
        }
    }

    m_entityScene->clear();
    m_entityScene->setSceneRect(-160, -160, 320, 320);
    const int selectedCollider = m_entityUi->colliderList->currentRow();
    for (std::size_t i = 0; i < profile.colliders.size(); ++i) {
        const auto& collider = profile.colliders[i];
        const auto outline = collider.outline();
        QPolygonF polygon;
        for (const auto& point : outline) {
            polygon << QPointF(point[0], point[1]);
        }
        const QColor color = static_cast<int>(i) == selectedCollider
            ? QColor(255, 170, 72) : QColor(89, 190, 220);
        const QPen pen(color, 1.8);
        QBrush brush(QColor(color.red(), color.green(), color.blue(), 35));
        const auto moveCollider = [this, i](QPointF delta) {
            auto moved = m_entity.profile().colliders[i];
            moved.offsetX += static_cast<float>(delta.x());
            moved.offsetY += static_cast<float>(delta.y());
            if (m_entity.setCollider(i, moved)) refreshEntity();
        };
        if (collider.shape == EntityColliderShape::Line && outline.size() == 2) {
            auto* line = new ColliderLineItem(
                QLineF(outline[0][0], outline[0][1], outline[1][0], outline[1][1]),
                pen, this, moveCollider);
            line->setData(0, static_cast<int>(i));
            m_entityScene->addItem(line);
        } else if (!polygon.isEmpty()) {
            auto* item = new ColliderPolygonItem(
                polygon, pen, collider.isTrigger ? QBrush(Qt::NoBrush) : brush,
                this, moveCollider);
            item->setData(0, static_cast<int>(i));
            item->setToolTip(QString::fromStdString(
                collider.name + " · " + collider.semantic + " · drag to move"));
            m_entityScene->addItem(item);
        }
        if (static_cast<int>(i) == selectedCollider &&
            (collider.shape == EntityColliderShape::Polygon ||
             collider.shape == EntityColliderShape::Line)) {
            for (std::size_t vertex = 0; vertex < outline.size(); ++vertex) {
                auto* handle = new ColliderVertexHandle(
                    QRectF(outline[vertex][0] - 4.0, outline[vertex][1] - 4.0, 8.0, 8.0),
                    QPen(QColor(255, 239, 170), 1.5),
                    QBrush(QColor(255, 170, 72)), this,
                    [this, colliderIndex = i, vertex](QPointF worldPoint) {
                        auto changed = m_entity.profile().colliders[colliderIndex];
                        const float angle = changed.rotation * 3.14159265358979323846f / 180.f;
                        const float x = static_cast<float>(worldPoint.x()) - changed.offsetX;
                        const float y = static_cast<float>(worldPoint.y()) - changed.offsetY;
                        changed.points[vertex] = {
                            x * std::cos(angle) + y * std::sin(angle),
                            -x * std::sin(angle) + y * std::cos(angle)};
                        if (m_entity.setCollider(colliderIndex, changed)) refreshEntity();
                    });
                handle->setData(0, static_cast<int>(i));
                handle->setData(1, static_cast<int>(vertex));
                handle->setToolTip(tr("Glisser pour déplacer ce sommet"));
                m_entityScene->addItem(handle);
            }
        }
    }
    m_entityScene->addLine(-160, 0, 160, 0, QPen(QColor(160, 90, 90), 1));
    m_entityScene->addLine(0, -160, 0, 160, QPen(QColor(90, 160, 110), 1));
    if (profile.colliders.empty()) {
        auto* hint = m_entityScene->addText(tr("Aucun collider"));
        hint->setDefaultTextColor(QColor(192, 202, 216));
        hint->setPos(-45, -12);
    }
    m_entityView->fitInView(m_entityScene->sceneRect(), Qt::KeepAspectRatio);
    refreshColliderProperties();
    m_entityUi->entityFileLabel->setText(
        (m_entity.path().empty() ? tr("Nouvelle entité") : pathLabel(m_entity.path())) +
        (m_entity.isDirty() ? tr(" · modifications non enregistrées") : QString{}));
    m_entityUi->entityStatusLabel->setText(
        tr("%1 collider(s) · aperçu des formes et décalages du profil WinEngine.")
            .arg(profile.colliders.size()));
}

void WinToolsMainWindow::refreshColliderProperties() {
    const int row = m_entityUi->colliderList->currentRow();
    const auto& colliders = m_entity.profile().colliders;
    const bool valid = row >= 0 && row < static_cast<int>(colliders.size());
    m_entityUi->colliderPropertiesGroup->setEnabled(valid);
    m_entityUi->removeColliderButton->setEnabled(valid);
    if (!valid) {
        m_entityUi->colliderVerticesLabel->setVisible(false);
        m_entityUi->colliderVerticesHost->setVisible(false);
        return;
    }
    const auto& collider = colliders[static_cast<std::size_t>(row)];
    const QSignalBlocker nameBlocker(m_entityUi->colliderNameEdit);
    const QSignalBlocker semanticBlocker(m_entityUi->colliderSemanticEdit);
    const QSignalBlocker offsetXBlocker(m_entityUi->colliderOffsetXSpinBox);
    const QSignalBlocker offsetYBlocker(m_entityUi->colliderOffsetYSpinBox);
    const QSignalBlocker rotationBlocker(m_entityUi->colliderRotationSpinBox);
    const QSignalBlocker widthBlocker(m_entityUi->colliderWidthSpinBox);
    const QSignalBlocker heightBlocker(m_entityUi->colliderHeightSpinBox);
    const QSignalBlocker radiusBlocker(m_entityUi->colliderRadiusSpinBox);
    const QSignalBlocker triggerBlocker(m_entityUi->colliderTriggerCheckBox);
    const QSignalBlocker verticesBlocker(m_entityUi->colliderVerticesTable);
    m_entityUi->colliderShapeValue->setText(
        QString::fromLatin1(EntityCollider::shapeName(collider.shape)));
    m_entityUi->colliderNameEdit->setText(QString::fromStdString(collider.name));
    m_entityUi->colliderSemanticEdit->setText(QString::fromStdString(collider.semantic));
    m_entityUi->colliderOffsetXSpinBox->setValue(collider.offsetX);
    m_entityUi->colliderOffsetYSpinBox->setValue(collider.offsetY);
    m_entityUi->colliderRotationSpinBox->setValue(collider.rotation);
    m_entityUi->colliderWidthSpinBox->setValue(collider.width);
    m_entityUi->colliderHeightSpinBox->setValue(collider.height);
    m_entityUi->colliderRadiusSpinBox->setValue(collider.radius);
    m_entityUi->colliderTriggerCheckBox->setChecked(collider.isTrigger);
    const bool hasSize = collider.shape == EntityColliderShape::Box ||
                         collider.shape == EntityColliderShape::Capsule;
    const bool hasRadius = collider.shape == EntityColliderShape::Circle ||
                           collider.shape == EntityColliderShape::Capsule;
    m_entityUi->colliderWidthSpinBox->setVisible(collider.shape == EntityColliderShape::Box);
    m_entityUi->colliderHeightSpinBox->setVisible(hasSize);
    m_entityUi->colliderRadiusSpinBox->setVisible(hasRadius);
    const bool editableVertices = collider.shape == EntityColliderShape::Polygon ||
                                  collider.shape == EntityColliderShape::Line;
    m_entityUi->colliderVerticesLabel->setVisible(editableVertices);
    m_entityUi->colliderVerticesHost->setVisible(editableVertices);
    m_entityUi->colliderVerticesTable->setRowCount(
        editableVertices ? static_cast<int>(collider.points.size()) : 0);
    for (std::size_t i = 0; i < collider.points.size() && editableVertices; ++i) {
        m_entityUi->colliderVerticesTable->setItem(static_cast<int>(i), 0,
            new QTableWidgetItem(QString::number(collider.points[i][0], 'g', 8)));
        m_entityUi->colliderVerticesTable->setItem(static_cast<int>(i), 1,
            new QTableWidgetItem(QString::number(collider.points[i][1], 'g', 8)));
    }
    const std::size_t minVertices = collider.shape == EntityColliderShape::Polygon ? 3u : 2u;
    m_entityUi->removeColliderVertexButton->setEnabled(
        editableVertices && collider.points.size() > minVertices);
    m_entityUi->addColliderVertexButton->setEnabled(editableVertices);
}

void WinToolsMainWindow::addCollider(EntityColliderShape shape) {
    const auto row = m_entity.addCollider(shape);
    refreshEntity();
    m_entityUi->colliderList->setCurrentRow(static_cast<int>(row));
}

void WinToolsMainWindow::applyColliderProperties() {
    const int row = m_entityUi->colliderList->currentRow();
    if (row < 0 || row >= static_cast<int>(m_entity.profile().colliders.size())) return;
    auto collider = m_entity.profile().colliders[static_cast<std::size_t>(row)];
    collider.name = m_entityUi->colliderNameEdit->text().trimmed().toStdString();
    collider.semantic = m_entityUi->colliderSemanticEdit->text().trimmed().toStdString();
    collider.offsetX = static_cast<float>(m_entityUi->colliderOffsetXSpinBox->value());
    collider.offsetY = static_cast<float>(m_entityUi->colliderOffsetYSpinBox->value());
    collider.rotation = static_cast<float>(m_entityUi->colliderRotationSpinBox->value());
    collider.width = static_cast<float>(m_entityUi->colliderWidthSpinBox->value());
    collider.height = static_cast<float>(m_entityUi->colliderHeightSpinBox->value());
    collider.radius = static_cast<float>(m_entityUi->colliderRadiusSpinBox->value());
    collider.isTrigger = m_entityUi->colliderTriggerCheckBox->isChecked();
    std::string error;
    if (!m_entity.setCollider(static_cast<std::size_t>(row), collider)) {
        if (!collider.validate(&error)) {
            showError(QString::fromStdString(error));
        }
        refreshEntity();
        return;
    }
    refreshEntity();
}

void WinToolsMainWindow::applyColliderVertices() {
    const int row = m_entityUi->colliderList->currentRow();
    if (row < 0 || row >= static_cast<int>(m_entity.profile().colliders.size())) return;
    auto collider = m_entity.profile().colliders[static_cast<std::size_t>(row)];
    if (collider.shape != EntityColliderShape::Polygon &&
        collider.shape != EntityColliderShape::Line) return;
    std::vector<std::array<float, 2>> points;
    auto* table = m_entityUi->colliderVerticesTable;
    for (int i = 0; i < table->rowCount(); ++i) {
        const auto* xItem = table->item(i, 0);
        const auto* yItem = table->item(i, 1);
        bool xOk = false;
        bool yOk = false;
        const float x = xItem ? xItem->text().toFloat(&xOk) : 0.f;
        const float y = yItem ? yItem->text().toFloat(&yOk) : 0.f;
        if (!xItem || !yItem || !xOk || !yOk ||
            !std::isfinite(x) || !std::isfinite(y)) {
            m_entityUi->entityStatusLabel->setText(
                tr("Chaque sommet doit avoir des coordonnées X/Y finies."));
            return;
        }
        points.push_back({x, y});
    }
    collider.points = std::move(points);
    std::string error;
    if (!m_entity.setCollider(static_cast<std::size_t>(row), collider)) {
        if (!collider.validate(&error)) {
            m_entityUi->entityStatusLabel->setText(QString::fromStdString(error));
        }
        return;
    }
    refreshEntity();
}

void WinToolsMainWindow::applyEntityLinks() {
    m_entity.setAssetLinks(
        m_entityUi->entityAnimationProjectEdit->text().trimmed().toStdString(),
        m_entityUi->entityDefaultClipEdit->text().trimmed().toStdString(),
        m_entityUi->entityFightingCharacterEdit->text().trimmed().toStdString());
    refreshEntity();
}

void WinToolsMainWindow::applyEntityMap(EntityMapKind kind) {
    QTableWidget* table = kind == EntityMapKind::Sound
        ? m_entityUi->entitySoundsTable
        : kind == EntityMapKind::Effect
            ? m_entityUi->entityEffectsTable
            : m_entityUi->entityCustomPropertiesTable;
    std::map<std::string, std::string> values;
    for (int row = 0; row < table->rowCount(); ++row) {
        const auto* keyItem = table->item(row, 0);
        const auto* valueItem = table->item(row, 1);
        if (!keyItem || !valueItem || keyItem->text().trimmed().isEmpty()) {
            m_entityUi->entityStatusLabel->setText(
                tr("Renseignez une clé avant d’enregistrer la table."));
            return;
        }
        values[keyItem->text().trimmed().toStdString()] = valueItem->text().toStdString();
    }
    if (!m_entity.replaceMap(kind, values)) {
        showError(tr("Une clé ne peut pas être vide."));
        return;
    }
    m_entityUi->entityFileLabel->setText(
        (m_entity.path().empty() ? tr("Nouvelle entité") : pathLabel(m_entity.path())) +
        tr(" · modifications non enregistrées"));
}

void WinToolsMainWindow::addEntityMapEntry(EntityMapKind kind) {
    const auto& profile = m_entity.profile();
    const auto& current = kind == EntityMapKind::Sound ? profile.sounds
        : kind == EntityMapKind::Effect ? profile.effects
                                        : profile.properties;
    const std::string prefix = kind == EntityMapKind::Sound ? "sound_"
        : kind == EntityMapKind::Effect ? "effect_" : "property_";
    int suffix = 1;
    std::string key;
    do { key = prefix + std::to_string(suffix++); } while (current.count(key));
    if (m_entity.setMapValue(kind, key, "")) refreshEntity();
}

void WinToolsMainWindow::removeEntityMapEntry(EntityMapKind kind) {
    QTableWidget* table = kind == EntityMapKind::Sound
        ? m_entityUi->entitySoundsTable
        : kind == EntityMapKind::Effect
            ? m_entityUi->entityEffectsTable
            : m_entityUi->entityCustomPropertiesTable;
    const int row = table->currentRow();
    if (row < 0 || !table->item(row, 0)) return;
    if (m_entity.removeMapValue(kind, table->item(row, 0)->text().toStdString())) {
        refreshEntity();
    }
}

void WinToolsMainWindow::chooseAudio() {
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Ouvrir un fichier audio"), {},
        tr("Audio (*.wav *.ogg *.flac *.mp3);;Tous les fichiers (*.*)"));
    if (file.isEmpty()) return;
    if (!m_audioReady) {
        win::AudioConfig audioConfig;
        audioConfig.autoInitialize = false;
        m_audioReady = m_audioManager.initialize(audioConfig);
        if (!m_audioReady) {
            showError(tr("WinEngine AudioManager n’a pas pu démarrer sur cette machine."));
            return;
        }
    }
    std::string error;
    if (!m_audioPreview.load(pathFromQString(file), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    m_audioUi->reverseAudioCheck->setChecked(false);
    m_audioUi->reverseAudioCheck->setEnabled(true);
    refreshAudio();
    setStatus(tr("Audio chargé — le curseur de la forme d’onde effectue un seek AudioManager."));
}

void WinToolsMainWindow::refreshAudio() {
    if (!m_waveform) return;
    m_waveform->setPeaks(m_audioPreview.waveform());
    m_waveform->setDuration(m_audioPreview.duration());
    m_waveform->setPosition(m_audioPreview.position());
    if (m_audioPreview.path().empty()) {
        m_audioUi->audioFileLabel->setText(tr("Aucun fichier audio chargé."));
        m_audioUi->playAudioButton->setEnabled(false);
        m_audioUi->stopAudioButton->setEnabled(false);
        m_audioUi->reverseAudioCheck->setEnabled(false);
        refreshAudioBankEntry();
        return;
    }
    m_audioUi->audioFileLabel->setText(
        tr("%1  ·  %2 s  ·  %3")
            .arg(pathLabel(m_audioPreview.path()))
            .arg(m_audioPreview.duration(), 0, 'f', 2)
            .arg(m_audioPreview.isReversed() ? tr("aperçu inversé") : tr("sens normal")));
    m_audioUi->playAudioButton->setEnabled(m_audioReady);
    m_audioUi->stopAudioButton->setEnabled(m_audioReady);
    m_audioUi->reverseAudioCheck->setEnabled(m_audioReady);
}

void WinToolsMainWindow::chooseAudioBank() {
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Ouvrir une banque audio"), {},
        tr("Banques audio (*.audiobank.json *.json);;Tous les fichiers (*.*)"));
    if (file.isEmpty()) return;
    std::string error;
    if (!m_audioBank.loadBank(pathFromQString(file), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshAudioBank();
    setStatus(tr("Banque audio chargée."));
}

void WinToolsMainWindow::saveAudioBank(bool saveAs) {
    if (!saveAs && !m_audioBank.getBankPath().empty()) {
        std::string error;
        if (!m_audioBank.saveBank(&error)) {
            showError(QString::fromStdString(error));
            return;
        }
        refreshAudioBank();
        setStatus(tr("Banque audio enregistrée."));
        return;
    }
    const QString file = QFileDialog::getSaveFileName(
        this, tr("Enregistrer la banque audio"), {},
        tr("Banque WinTools (*.audiobank.json);;JSON (*.json)"));
    if (file.isEmpty()) return;
    std::string error;
    if (!m_audioBank.saveBankAs(pathFromQString(file), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshAudioBank();
    setStatus(tr("Banque audio enregistrée : %1").arg(file));
}

void WinToolsMainWindow::addAudioBankEntry() {
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Ajouter un fichier à la banque audio"), {},
        tr("Audio (*.wav *.ogg *.flac *.mp3);;Tous les fichiers (*.*)"));
    if (file.isEmpty()) return;
    std::string error;
    if (!m_audioBank.addReference(pathFromQString(file), win::SoundCategory::SFX, &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshAudioBank();
    m_audioUi->audioBankEntryList->setCurrentRow(
        static_cast<int>(m_audioBank.getDocument().entries.size()) - 1);
}

void WinToolsMainWindow::refreshAudioBank() {
    const int selected = m_audioUi->audioBankEntryList->currentRow();
    const auto& document = m_audioBank.getDocument();
    {
        const QSignalBlocker blocker(m_audioUi->audioBankEntryList);
        m_audioUi->audioBankEntryList->clear();
        for (const auto& entry : document.entries) {
            m_audioUi->audioBankEntryList->addItem(
                QStringLiteral("%1 · %2")
                    .arg(QString::fromStdString(entry.id))
                    .arg(pathLabel(std::filesystem::u8path(entry.filePath))));
        }
        if (!document.entries.empty()) {
            m_audioUi->audioBankEntryList->setCurrentRow(std::clamp(
                selected, 0, static_cast<int>(document.entries.size()) - 1));
        }
    }
    const QString target = m_audioBank.getBankPath().empty()
        ? tr("Nouvelle banque non enregistrée")
        : pathLabel(m_audioBank.getBankPath());
    m_audioUi->audioBankStatusLabel->setText(
        tr("%1 · %2 entrée(s)%3")
            .arg(target)
            .arg(document.entries.size())
            .arg(m_audioBank.isDirty() ? tr(" · modifications non enregistrées") : QString{}));
    refreshAudioBankEntry();
}

void WinToolsMainWindow::refreshAudioBankEntry() {
    const int row = m_audioUi->audioBankEntryList->currentRow();
    const auto& entries = m_audioBank.getDocument().entries;
    const bool valid = row >= 0 && row < static_cast<int>(entries.size());
    m_audioUi->audioBankInspector->setEnabled(valid);
    m_audioUi->removeAudioBankEntryButton->setEnabled(valid);
    if (!valid) {
        m_audioUi->audioBankEntryTitle->setText(tr("Sélectionnez une entrée"));
        return;
    }
    const auto& entry = entries[static_cast<std::size_t>(row)];
    const QSignalBlocker trimStartBlocker(m_audioUi->audioTrimStartSpinBox);
    const QSignalBlocker trimEndBlocker(m_audioUi->audioTrimEndSpinBox);
    const QSignalBlocker fadeInBlocker(m_audioUi->audioFadeInSpinBox);
    const QSignalBlocker fadeOutBlocker(m_audioUi->audioFadeOutSpinBox);
    const QSignalBlocker gainBlocker(m_audioUi->audioGainSpinBox);
    const QSignalBlocker volumeBlocker(m_audioUi->audioVolumeSpinBox);
    const QSignalBlocker pitchBlocker(m_audioUi->audioPitchSpinBox);
    const QSignalBlocker panBlocker(m_audioUi->audioPanSpinBox);
    const QSignalBlocker effectBlocker(m_audioUi->audioEffectComboBox);
    const QSignalBlocker categoryBlocker(m_audioUi->audioCategoryComboBox);
    const QSignalBlocker loopBlocker(m_audioUi->audioLoopCheckBox);
    const QSignalBlocker loopPointsBlocker(m_audioUi->audioLoopPointsCheckBox);
    const QSignalBlocker loopStartBlocker(m_audioUi->audioLoopStartSpinBox);
    const QSignalBlocker loopEndBlocker(m_audioUi->audioLoopEndSpinBox);
    const QSignalBlocker effectMixBlocker(m_audioUi->audioEffectMixSpinBox);
    const QSignalBlocker reverseBlocker(m_audioUi->audioReverseCheckBox);
    const QSignalBlocker normalizeBlocker(m_audioUi->audioNormalizeCheckBox);
    const QSignalBlocker bakePitchBlocker(m_audioUi->audioBakePitchCheckBox);
    const QSignalBlocker bakeEffectBlocker(m_audioUi->audioBakeEffectCheckBox);
    m_audioUi->audioBankEntryTitle->setText(
        QStringLiteral("%1 · %2")
            .arg(QString::fromStdString(entry.id))
            .arg(pathLabel(std::filesystem::u8path(entry.filePath))));
    m_audioUi->audioTrimStartSpinBox->setValue(entry.trimStart);
    m_audioUi->audioTrimEndSpinBox->setValue(entry.trimEnd);
    m_audioUi->audioFadeInSpinBox->setValue(entry.fadeIn);
    m_audioUi->audioFadeOutSpinBox->setValue(entry.fadeOut);
    m_audioUi->audioGainSpinBox->setValue(entry.gain);
    m_audioUi->audioVolumeSpinBox->setValue(entry.volume);
    m_audioUi->audioPitchSpinBox->setValue(entry.pitch);
    m_audioUi->audioPanSpinBox->setValue(entry.pan);
    m_audioUi->audioEffectComboBox->setCurrentIndex(
        std::clamp(static_cast<int>(entry.effect), 0,
                   m_audioUi->audioEffectComboBox->count() - 1));
    const int categoryIndex = entry.category == win::SoundCategory::Music ? 0
        : entry.category == win::SoundCategory::SFX ? 1
        : entry.category == win::SoundCategory::Voice ? 2
        : entry.category == win::SoundCategory::UI ? 3 : 4;
    m_audioUi->audioCategoryComboBox->setCurrentIndex(categoryIndex);
    m_audioUi->audioLoopCheckBox->setChecked(entry.loop);
    m_audioUi->audioLoopPointsCheckBox->setChecked(entry.hasLoopPoints);
    m_audioUi->audioLoopStartSpinBox->setValue(entry.loopStart);
    m_audioUi->audioLoopEndSpinBox->setValue(entry.loopEnd);
    m_audioUi->audioEffectMixSpinBox->setValue(entry.effectMix);
    m_audioUi->audioLoopPointsCheckBox->setEnabled(entry.loop);
    m_audioUi->audioLoopStartSpinBox->setEnabled(entry.loop && entry.hasLoopPoints);
    m_audioUi->audioLoopEndSpinBox->setEnabled(entry.loop && entry.hasLoopPoints);
    m_audioUi->audioEffectMixSpinBox->setEnabled(
        entry.effect != win::AudioEffectType::None);
    m_audioUi->audioReverseCheckBox->setChecked(entry.reverse);
    m_audioUi->audioNormalizeCheckBox->setChecked(entry.normalize);
    m_audioUi->audioBakePitchCheckBox->setChecked(entry.bakePitch);
    m_audioUi->audioBakeEffectCheckBox->setChecked(entry.bakeEffect);
}

void WinToolsMainWindow::applyAudioBankEntry() {
    const int row = m_audioUi->audioBankEntryList->currentRow();
    const auto& entries = m_audioBank.getDocument().entries;
    if (row < 0 || row >= static_cast<int>(entries.size())) return;
    auto entry = entries[static_cast<std::size_t>(row)];
    entry.trimStart = static_cast<float>(m_audioUi->audioTrimStartSpinBox->value());
    entry.trimEnd = static_cast<float>(m_audioUi->audioTrimEndSpinBox->value());
    entry.fadeIn = static_cast<float>(m_audioUi->audioFadeInSpinBox->value());
    entry.fadeOut = static_cast<float>(m_audioUi->audioFadeOutSpinBox->value());
    entry.gain = static_cast<float>(m_audioUi->audioGainSpinBox->value());
    entry.volume = static_cast<float>(m_audioUi->audioVolumeSpinBox->value());
    entry.pitch = static_cast<float>(m_audioUi->audioPitchSpinBox->value());
    entry.pan = static_cast<float>(m_audioUi->audioPanSpinBox->value());
    entry.effect = static_cast<win::AudioEffectType>(
        m_audioUi->audioEffectComboBox->currentIndex());
    const int categoryIndex = m_audioUi->audioCategoryComboBox->currentIndex();
    entry.category = categoryIndex == 0 ? win::SoundCategory::Music
        : categoryIndex == 1 ? win::SoundCategory::SFX
        : categoryIndex == 2 ? win::SoundCategory::Voice
        : categoryIndex == 3 ? win::SoundCategory::UI : win::SoundCategory::Ambient;
    entry.loop = m_audioUi->audioLoopCheckBox->isChecked();
    entry.hasLoopPoints = entry.loop &&
        m_audioUi->audioLoopPointsCheckBox->isChecked();
    entry.loopStart = static_cast<float>(m_audioUi->audioLoopStartSpinBox->value());
    entry.loopEnd = static_cast<float>(m_audioUi->audioLoopEndSpinBox->value());
    entry.effectMix = static_cast<float>(m_audioUi->audioEffectMixSpinBox->value());
    entry.reverse = m_audioUi->audioReverseCheckBox->isChecked();
    entry.normalize = m_audioUi->audioNormalizeCheckBox->isChecked();
    entry.bakePitch = m_audioUi->audioBakePitchCheckBox->isChecked();
    entry.bakeEffect = m_audioUi->audioBakeEffectCheckBox->isChecked();
    std::string error;
    if (!m_audioBank.updateEntry(static_cast<std::size_t>(row), entry, &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshAudioBank();
}

void WinToolsMainWindow::exportAudioBankEntry() {
    const int row = m_audioUi->audioBankEntryList->currentRow();
    const auto& entries = m_audioBank.getDocument().entries;
    if (row < 0 || row >= static_cast<int>(entries.size())) return;
    const QString path = QFileDialog::getSaveFileName(
        this, tr("Exporter l’audio traité"), {},
        tr("WAV (*.wav);;OGG Vorbis (*.ogg);;FLAC (*.flac)"));
    if (path.isEmpty()) return;
    std::string error;
    if (!m_audioBank.exportEditedAudio(entries[static_cast<std::size_t>(row)],
                                       pathFromQString(path), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    m_audioUi->audioExportStatusLabel->setText(
        tr("Export traité terminé : %1").arg(path));
}

std::string WinToolsMainWindow::selectedParticleEmitter() const {
    const auto* item = m_particleUi->particleEmitterList->currentItem();
    return item ? item->data(Qt::UserRole).toString().toStdString() : std::string{};
}

void WinToolsMainWindow::addParticlePreset() {
    const QString prefix = m_particleUi->particlePresetComboBox->currentText()
        .toLower().replace(' ', '_');
    int suffix = 1;
    std::string name;
    do {
        name = QStringLiteral("%1_%2").arg(prefix).arg(suffix++).toStdString();
    } while (m_particleSystem.hasEmitter(name));
    const auto type = static_cast<win::Effects::PresetType>(
        m_particleUi->particlePresetComboBox->currentIndex());
    m_particleSystem.addPreset(name, type, {0.f, 0.f});
    m_particleSystem.getEmitter(name).active = false;
    refreshParticles();
    for (int i = 0; i < m_particleUi->particleEmitterList->count(); ++i) {
        if (m_particleUi->particleEmitterList->item(i)->data(Qt::UserRole).toString().toStdString() == name) {
            m_particleUi->particleEmitterList->setCurrentRow(i);
            break;
        }
    }
    setStatus(tr("Preset moteur créé : %1").arg(QString::fromStdString(name)));
}

void WinToolsMainWindow::addParticleEmitter() {
    int suffix = 1;
    std::string name;
    do {
        name = "emitter_" + std::to_string(suffix++);
    } while (m_particleSystem.hasEmitter(name));
    m_particleSystem.addEmitter(name, {0.f, 0.f});
    m_particleSystem.getEmitter(name).active = false;
    refreshParticles();
    for (int i = 0; i < m_particleUi->particleEmitterList->count(); ++i) {
        if (m_particleUi->particleEmitterList->item(i)->data(Qt::UserRole).toString().toStdString() == name) {
            m_particleUi->particleEmitterList->setCurrentRow(i);
            break;
        }
    }
    setStatus(tr("Émetteur moteur vide créé : %1").arg(QString::fromStdString(name)));
}

void WinToolsMainWindow::openParticleConfig() {
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Ouvrir une configuration d’émetteur"), {},
        tr("Configurations particules (*.json *.ini);;Tous les fichiers (*.*)"));
    if (file.isEmpty()) return;
    auto name = selectedParticleEmitter();
    if (name.empty()) {
        addParticleEmitter();
        name = selectedParticleEmitter();
    }
    const std::string encoded = pathFromQString(file).string();
    const bool loaded = file.endsWith(".ini", Qt::CaseInsensitive)
        ? m_particleSystem.loadConfigINI(name, encoded)
        : m_particleSystem.loadConfigJSON(name, encoded);
    if (!loaded) {
        showError(tr("WinEngine n’a pas pu charger cette configuration d’émetteur."));
        return;
    }
    refreshParticles();
    setStatus(tr("Configuration d’émetteur chargée dans %1.").arg(QString::fromStdString(name)));
}

void WinToolsMainWindow::saveParticleConfig() {
    const auto name = selectedParticleEmitter();
    if (name.empty()) {
        showError(tr("Sélectionnez ou créez un émetteur avant l’enregistrement."));
        return;
    }
    const QString file = QFileDialog::getSaveFileName(
        this, tr("Enregistrer la configuration d’émetteur"), {},
        tr("Configuration JSON (*.json);;Configuration INI (*.ini)"));
    if (file.isEmpty()) return;
    const std::string encoded = pathFromQString(file).string();
    const bool saved = file.endsWith(".ini", Qt::CaseInsensitive)
        ? m_particleSystem.saveConfigINI(name, encoded)
        : m_particleSystem.saveConfigJSON(name, encoded);
    if (!saved) {
        showError(tr("WinEngine n’a pas pu enregistrer cette configuration."));
        return;
    }
    setStatus(tr("Configuration de %1 enregistrée : %2")
        .arg(QString::fromStdString(name), file));
}

void WinToolsMainWindow::applyParticleProperties() {
    const auto name = selectedParticleEmitter();
    if (name.empty()) return;
    auto& config = m_particleSystem.getConfig(name);
    config.shape = static_cast<win::Effects::ParticleShape>(
        m_particleUi->particleShapeComboBox->currentIndex());
    config.emitterShape = static_cast<win::Effects::EmitterShape>(
        m_particleUi->particleEmitterShapeComboBox->currentIndex());
    config.emissionRate = static_cast<float>(m_particleUi->particleRateSpinBox->value());
    config.maxParticles = m_particleUi->particleMaxSpinBox->value();
    config.burstCount = m_particleUi->particleBurstSpinBox->value();
    config.startSize = static_cast<float>(m_particleUi->particleStartSizeSpinBox->value());
    config.endSize = static_cast<float>(m_particleUi->particleEndSizeSpinBox->value());
    config.minSize = static_cast<float>(m_particleUi->particleMinSizeSpinBox->value());
    config.maxSize = std::max(config.minSize, static_cast<float>(
        m_particleUi->particleMaxSizeSpinBox->value()));
    config.sizeRandom = m_particleUi->particleSizeRandomCheckBox->isChecked();
    config.minLifetime = static_cast<float>(m_particleUi->particleLifetimeMinSpinBox->value());
    config.maxLifetime = std::max(config.minLifetime, static_cast<float>(
        m_particleUi->particleLifetimeMaxSpinBox->value()));
    config.minSpeed = static_cast<float>(m_particleUi->particleSpeedMinSpinBox->value());
    config.maxSpeed = std::max(config.minSpeed, static_cast<float>(
        m_particleUi->particleSpeedMaxSpinBox->value()));
    config.gravity = static_cast<float>(m_particleUi->particleGravitySpinBox->value());
    config.spread = static_cast<float>(m_particleUi->particleSpreadSpinBox->value());
    config.drag = static_cast<float>(m_particleUi->particleDragSpinBox->value());
    config.turbulence = static_cast<float>(m_particleUi->particleTurbulenceSpinBox->value());
    config.rotate = m_particleUi->particleRotateCheckBox->isChecked();
    config.minRotationSpeed = static_cast<float>(
        m_particleUi->particleRotationMinSpinBox->value());
    config.maxRotationSpeed = std::max(config.minRotationSpeed, static_cast<float>(
        m_particleUi->particleRotationMaxSpinBox->value()));
    config.radialDirection = m_particleUi->particleRadialDirectionCheckBox->isChecked();
    config.alignToDirection = m_particleUi->particleAlignDirectionCheckBox->isChecked();
    config.colorRandom = m_particleUi->particleColorRandomCheckBox->isChecked();
    config.emitterRadius = static_cast<float>(
        m_particleUi->particleEmitterRadiusSpinBox->value());
    config.emitterRingThickness = static_cast<float>(
        m_particleUi->particleEmitterRingSpinBox->value());
    config.emitterSize = {
        static_cast<float>(m_particleUi->particleEmitterWidthSpinBox->value()),
        static_cast<float>(m_particleUi->particleEmitterHeightSpinBox->value())};
    config.emitterConeAngle = static_cast<float>(
        m_particleUi->particleEmitterConeSpinBox->value());
    const QColor startColor = m_particleUi->particleStartColorButton
        ->property("particleColor").value<QColor>();
    const QColor endColor = m_particleUi->particleEndColorButton
        ->property("particleColor").value<QColor>();
    if (startColor.isValid()) {
        config.startColor = sf::Color(startColor.red(), startColor.green(),
                                       startColor.blue(), startColor.alpha());
    }
    if (endColor.isValid()) {
        config.endColor = sf::Color(endColor.red(), endColor.green(),
                                     endColor.blue(), endColor.alpha());
    }
    config.glow = m_particleUi->particleGlowCheckBox->isChecked();
    config.trail = m_particleUi->particleTrailCheckBox->isChecked();
    config.fadeOut = m_particleUi->particleFadeCheckBox->isChecked();
    refreshParticles();
}

void WinToolsMainWindow::refreshParticles() {
    if (!m_particleUi || !m_particleScene) return;
    const auto selected = selectedParticleEmitter();
    const auto names = m_particleSystem.getEmitterNames();
    {
        const QSignalBlocker blocker(m_particleUi->particleEmitterList);
        m_particleUi->particleEmitterList->clear();
        for (const auto& name : names) {
            auto* item = new QListWidgetItem(QString::fromStdString(name),
                                             m_particleUi->particleEmitterList);
            item->setData(Qt::UserRole, QString::fromStdString(name));
            if (name == selected) {
                m_particleUi->particleEmitterList->setCurrentItem(item);
            }
        }
        if (!names.empty() && m_particleUi->particleEmitterList->currentRow() < 0) {
            m_particleUi->particleEmitterList->setCurrentRow(0);
        }
    }
    const auto name = selectedParticleEmitter();
    const bool hasEmitter = !name.empty() && m_particleSystem.hasEmitter(name);
    m_particleUi->particleInspector->setEnabled(hasEmitter);
    m_particleUi->removeParticleEmitterButton->setEnabled(hasEmitter);
    m_particleUi->playParticleButton->setEnabled(hasEmitter);
    m_particleUi->burstParticleButton->setEnabled(hasEmitter);
    m_particleUi->stopParticleButton->setEnabled(hasEmitter);
    m_particleUi->saveParticleConfigButton->setEnabled(hasEmitter);

    m_particleScene->clear();
    m_particleScene->setSceneRect(-320, -220, 640, 440);
    m_particleScene->addLine(-320, 0, 320, 0, QPen(QColor(160, 90, 90), 1));
    m_particleScene->addLine(0, -220, 0, 220, QPen(QColor(90, 160, 110), 1));
    std::size_t activeParticleCount = 0;
    for (const auto& emitterName : names) {
        auto& emitter = m_particleSystem.getEmitter(emitterName);
        if (emitterName == name) {
            m_particleUi->particleEmitterTitle->setText(QString::fromStdString(emitterName));
            const auto& config = emitter.config;
            const QSignalBlocker shapeBlocker(m_particleUi->particleShapeComboBox);
            const QSignalBlocker emitterShapeBlocker(m_particleUi->particleEmitterShapeComboBox);
            const QSignalBlocker rateBlocker(m_particleUi->particleRateSpinBox);
            const QSignalBlocker maxBlocker(m_particleUi->particleMaxSpinBox);
            const QSignalBlocker burstBlocker(m_particleUi->particleBurstSpinBox);
            const QSignalBlocker sizeStartBlocker(m_particleUi->particleStartSizeSpinBox);
            const QSignalBlocker sizeEndBlocker(m_particleUi->particleEndSizeSpinBox);
            const QSignalBlocker sizeMinBlocker(m_particleUi->particleMinSizeSpinBox);
            const QSignalBlocker sizeMaxBlocker(m_particleUi->particleMaxSizeSpinBox);
            const QSignalBlocker lifetimeMinBlocker(m_particleUi->particleLifetimeMinSpinBox);
            const QSignalBlocker lifetimeMaxBlocker(m_particleUi->particleLifetimeMaxSpinBox);
            const QSignalBlocker speedMinBlocker(m_particleUi->particleSpeedMinSpinBox);
            const QSignalBlocker speedMaxBlocker(m_particleUi->particleSpeedMaxSpinBox);
            const QSignalBlocker gravityBlocker(m_particleUi->particleGravitySpinBox);
            const QSignalBlocker spreadBlocker(m_particleUi->particleSpreadSpinBox);
            const QSignalBlocker dragBlocker(m_particleUi->particleDragSpinBox);
            const QSignalBlocker turbulenceBlocker(m_particleUi->particleTurbulenceSpinBox);
            const QSignalBlocker rotationMinBlocker(m_particleUi->particleRotationMinSpinBox);
            const QSignalBlocker rotationMaxBlocker(m_particleUi->particleRotationMaxSpinBox);
            const QSignalBlocker emitterRadiusBlocker(m_particleUi->particleEmitterRadiusSpinBox);
            const QSignalBlocker emitterRingBlocker(m_particleUi->particleEmitterRingSpinBox);
            const QSignalBlocker emitterWidthBlocker(m_particleUi->particleEmitterWidthSpinBox);
            const QSignalBlocker emitterHeightBlocker(m_particleUi->particleEmitterHeightSpinBox);
            const QSignalBlocker emitterConeBlocker(m_particleUi->particleEmitterConeSpinBox);
            const QSignalBlocker glowBlocker(m_particleUi->particleGlowCheckBox);
            const QSignalBlocker trailBlocker(m_particleUi->particleTrailCheckBox);
            const QSignalBlocker fadeBlocker(m_particleUi->particleFadeCheckBox);
            const QSignalBlocker sizeRandomBlocker(m_particleUi->particleSizeRandomCheckBox);
            const QSignalBlocker rotateBlocker(m_particleUi->particleRotateCheckBox);
            const QSignalBlocker radialBlocker(m_particleUi->particleRadialDirectionCheckBox);
            const QSignalBlocker alignBlocker(m_particleUi->particleAlignDirectionCheckBox);
            const QSignalBlocker colorRandomBlocker(m_particleUi->particleColorRandomCheckBox);
            m_particleUi->particleShapeComboBox->setCurrentIndex(static_cast<int>(config.shape));
            m_particleUi->particleEmitterShapeComboBox->setCurrentIndex(static_cast<int>(config.emitterShape));
            m_particleUi->particleRateSpinBox->setValue(config.emissionRate);
            m_particleUi->particleMaxSpinBox->setValue(config.maxParticles);
            m_particleUi->particleBurstSpinBox->setValue(config.burstCount);
            m_particleUi->particleStartSizeSpinBox->setValue(config.startSize);
            m_particleUi->particleEndSizeSpinBox->setValue(config.endSize);
            m_particleUi->particleMinSizeSpinBox->setValue(config.minSize);
            m_particleUi->particleMaxSizeSpinBox->setValue(config.maxSize);
            m_particleUi->particleSizeRandomCheckBox->setChecked(config.sizeRandom);
            m_particleUi->particleLifetimeMinSpinBox->setValue(config.minLifetime);
            m_particleUi->particleLifetimeMaxSpinBox->setValue(config.maxLifetime);
            m_particleUi->particleSpeedMinSpinBox->setValue(config.minSpeed);
            m_particleUi->particleSpeedMaxSpinBox->setValue(config.maxSpeed);
            m_particleUi->particleGravitySpinBox->setValue(config.gravity);
            m_particleUi->particleSpreadSpinBox->setValue(config.spread);
            m_particleUi->particleDragSpinBox->setValue(config.drag);
            m_particleUi->particleTurbulenceSpinBox->setValue(config.turbulence);
            m_particleUi->particleRotateCheckBox->setChecked(config.rotate);
            m_particleUi->particleRotationMinSpinBox->setValue(config.minRotationSpeed);
            m_particleUi->particleRotationMaxSpinBox->setValue(config.maxRotationSpeed);
            m_particleUi->particleRadialDirectionCheckBox->setChecked(config.radialDirection);
            m_particleUi->particleAlignDirectionCheckBox->setChecked(config.alignToDirection);
            m_particleUi->particleColorRandomCheckBox->setChecked(config.colorRandom);
            m_particleUi->particleEmitterRadiusSpinBox->setValue(config.emitterRadius);
            m_particleUi->particleEmitterRingSpinBox->setValue(config.emitterRingThickness);
            m_particleUi->particleEmitterWidthSpinBox->setValue(config.emitterSize.x);
            m_particleUi->particleEmitterHeightSpinBox->setValue(config.emitterSize.y);
            m_particleUi->particleEmitterConeSpinBox->setValue(config.emitterConeAngle);
            const auto updateColorButton = [](QPushButton* button,
                                              const sf::Color& color) {
                const QColor value(color.r, color.g, color.b, color.a);
                button->setProperty("particleColor", value);
                button->setStyleSheet(QStringLiteral("background-color: %1;")
                                          .arg(value.name(QColor::HexArgb)));
            };
            updateColorButton(m_particleUi->particleStartColorButton, config.startColor);
            updateColorButton(m_particleUi->particleEndColorButton, config.endColor);
            m_particleUi->particleGlowCheckBox->setChecked(config.glow);
            m_particleUi->particleTrailCheckBox->setChecked(config.trail);
            m_particleUi->particleFadeCheckBox->setChecked(config.fadeOut);
        }
        if (emitterName == name && emitter.particles.empty()) {
            m_particleScene->addEllipse(
                emitter.position.x - 5.f, emitter.position.y - 5.f, 10.f, 10.f,
                QPen(QColor(255, 190, 80), 1.5), QBrush(QColor(255, 190, 80, 90)));
        }
        for (const auto& particle : emitter.particles) {
            if (!particle.active) continue;
            ++activeParticleCount;
            const QColor color(particle.color.r, particle.color.g,
                               particle.color.b, particle.color.a);
            const float size = std::max(1.f, particle.size);
            const QPointF center(particle.position.x, particle.position.y);
            if (emitter.config.trail && particle.trailPositions.size() > 1) {
                for (std::size_t i = 1; i < particle.trailPositions.size(); ++i) {
                    const auto& a = particle.trailPositions[i - 1];
                    const auto& b = particle.trailPositions[i];
                    auto* trail = m_particleScene->addLine(
                        a.x, a.y, b.x, b.y, QPen(QColor(color.red(), color.green(),
                            color.blue(), color.alpha() / 2), 1.2));
                    trail->setZValue(-1);
                }
            }
            if (emitter.config.glow && emitterName == name) {
                m_particleScene->addEllipse(center.x() - size * 2, center.y() - size * 2,
                    size * 4, size * 4, Qt::NoPen,
                    QBrush(QColor(color.red(), color.green(), color.blue(), color.alpha() / 8)));
            }
            QGraphicsItem* shapeItem = nullptr;
            switch (emitter.config.shape) {
            case win::Effects::ParticleShape::Circle:
                shapeItem = m_particleScene->addEllipse(
                    center.x() - size, center.y() - size, size * 2, size * 2,
                    Qt::NoPen, QBrush(color));
                break;
            case win::Effects::ParticleShape::Line:
                shapeItem = m_particleScene->addLine(
                    center.x(), center.y(),
                    center.x() - particle.velocity.x * 0.05,
                    center.y() - particle.velocity.y * 0.05,
                    QPen(color, 2));
                break;
            case win::Effects::ParticleShape::Triangle:
            case win::Effects::ParticleShape::Star:
            case win::Effects::ParticleShape::Heart: {
                QPolygonF polygon;
                const int points = emitter.config.shape == win::Effects::ParticleShape::Star ? 10 :
                    (emitter.config.shape == win::Effects::ParticleShape::Heart ? 8 : 3);
                for (int i = 0; i < points; ++i) {
                    const float angle = static_cast<float>(i) * 6.2831853f /
                                        static_cast<float>(points) - 1.5707963f;
                    const float radius = (points == 10 && i % 2) ? size * 0.45f : size;
                    polygon << QPointF(center.x() + std::cos(angle) * radius,
                                       center.y() + std::sin(angle) * radius);
                }
                shapeItem = m_particleScene->addPolygon(
                    polygon, Qt::NoPen, QBrush(color));
                break;
            }
            case win::Effects::ParticleShape::Rectangle:
            case win::Effects::ParticleShape::Sprite:
                shapeItem = m_particleScene->addRect(
                    center.x() - size / 2, center.y() - size / 2, size, size,
                    Qt::NoPen, QBrush(color));
                break;
            }
            if (shapeItem) {
                shapeItem->setRotation(particle.rotation);
                shapeItem->setToolTip(QString::fromStdString(emitterName));
            }
        }
    }
    m_particleUi->particleStatsLabel->setText(
        tr("%1 émetteur(s) · %2 particule(s) actives")
            .arg(names.size()).arg(activeParticleCount));
    const auto* selectedEmitter = hasEmitter ? &m_particleSystem.getEmitter(name) : nullptr;
    if (selectedEmitter && selectedEmitter->config.shape == win::Effects::ParticleShape::Sprite) {
        m_particleUi->particleStatusLabel->setText(
            tr("Simulation ParticleSystem active. L’aperçu Qt montre la géométrie de remplacement; texture sprite absente."));
    } else {
        m_particleUi->particleStatusLabel->setText(
            tr("Simulation et configuration réelles de win::Effects::ParticleSystem; export JSON/INI via l’API moteur."));
    }
}

void WinToolsMainWindow::newDataStudioDocument() {
    m_dataStudioDocument = win::tools::DataStudioDocument{};
    m_dataStudioDocument.customPacks.emplace_back();
    m_dataStudioPath.clear();
    m_dataStudioDirty = true;
    refreshDataStudio();
}

void WinToolsMainWindow::openDataStudioDocument() {
    const QString file = QFileDialog::getOpenFileName(
        this, tr("Ouvrir les données WinEngine"), {},
        tr("Données WinTools (*.wtdata.json *.json);;Tous les fichiers (*.*)"));
    if (file.isEmpty()) return;
    win::tools::DataStudioDocument loaded;
    std::string error;
    const auto path = pathFromQString(file);
    if (!loaded.load(path, &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    m_dataStudioDocument = std::move(loaded);
    m_dataStudioPath = path;
    m_dataStudioDirty = false;
    refreshDataStudio();
    setStatus(tr("Données du projet chargées : %1").arg(file));
}

void WinToolsMainWindow::saveDataStudioDocument(bool saveAs) {
    if (saveAs || m_dataStudioPath.empty()) {
        QString file = QFileDialog::getSaveFileName(
            this, tr("Enregistrer les données WinEngine"), {},
            tr("Données WinTools (*.wtdata.json);;JSON (*.json)"));
        if (file.isEmpty()) return;
        if (!file.endsWith(".json", Qt::CaseInsensitive)) file += ".wtdata.json";
        m_dataStudioPath = pathFromQString(file);
    }
    std::string error;
    if (!m_dataStudioDocument.save(m_dataStudioPath, &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    m_dataStudioDirty = false;
    refreshDataStudio();
    setStatus(tr("Document de données enregistré : %1").arg(pathLabel(m_dataStudioPath)));
}

void WinToolsMainWindow::refreshDataStudio() {
    if (!m_dataStudioUi) return;
    const int selected = m_dataStudioUi->customPackList->currentRow();
    {
        const QSignalBlocker blocker(m_dataStudioUi->customPackList);
        m_dataStudioUi->customPackList->clear();
        for (const auto& pack : m_dataStudioDocument.customPacks) {
            m_dataStudioUi->customPackList->addItem(
                QStringLiteral("%1 · %2")
                    .arg(QString::fromStdString(pack.id))
                    .arg(QString::fromStdString(pack.category)));
        }
        if (!m_dataStudioDocument.customPacks.empty()) {
            m_dataStudioUi->customPackList->setCurrentRow(std::clamp(
                selected, 0, static_cast<int>(m_dataStudioDocument.customPacks.size()) - 1));
        }
    }
    const QSignalBlocker nameBlocker(m_dataStudioUi->dataDocumentNameEdit);
    m_dataStudioUi->dataDocumentNameEdit->setText(
        QString::fromStdString(m_dataStudioDocument.name));
    const int row = m_dataStudioUi->customPackList->currentRow();
    const bool valid = row >= 0 &&
        row < static_cast<int>(m_dataStudioDocument.customPacks.size());
    m_dataStudioUi->customPackInspector->setEnabled(valid);
    m_dataStudioUi->removeCustomPackButton->setEnabled(valid);
    auto fillTable = [](QTableWidget* table, const auto& values, auto stringify) {
        const QSignalBlocker blocker(table);
        table->setRowCount(static_cast<int>(values.size()));
        int rowIndex = 0;
        for (const auto& [key, value] : values) {
            table->setItem(rowIndex, 0, new QTableWidgetItem(QString::fromStdString(key)));
            table->setItem(rowIndex, 1, new QTableWidgetItem(stringify(value)));
            ++rowIndex;
        }
    };
    if (!valid) {
        for (auto* table : {m_dataStudioUi->stringValuesTable,
                            m_dataStudioUi->floatValuesTable,
                            m_dataStudioUi->intValuesTable}) {
            const QSignalBlocker blocker(table);
            table->setRowCount(0);
        }
    } else {
        const auto& pack = m_dataStudioDocument.customPacks[static_cast<std::size_t>(row)];
        const QSignalBlocker idBlocker(m_dataStudioUi->customPackIdEdit);
        const QSignalBlocker categoryBlocker(m_dataStudioUi->customPackCategoryEdit);
        m_dataStudioUi->customPackIdEdit->setText(QString::fromStdString(pack.id));
        m_dataStudioUi->customPackCategoryEdit->setText(QString::fromStdString(pack.category));
        fillTable(m_dataStudioUi->stringValuesTable, pack.strings,
                  [](const std::string& value) { return QString::fromStdString(value); });
        fillTable(m_dataStudioUi->floatValuesTable, pack.floats,
                  [](float value) { return QString::number(value, 'g', 8); });
        fillTable(m_dataStudioUi->intValuesTable, pack.ints,
                  [](int value) { return QString::number(value); });
    }
    const QString target = m_dataStudioPath.empty()
        ? tr("Nouveau document")
        : pathLabel(m_dataStudioPath);
    m_dataStudioUi->dataDocumentStatusLabel->setText(
        target + (m_dataStudioDirty ? tr(" · modifications non enregistrées") : QString{}));
}

void WinToolsMainWindow::applyDataStudioPackProperties() {
    const int row = m_dataStudioUi->customPackList->currentRow();
    if (row < 0 || row >= static_cast<int>(m_dataStudioDocument.customPacks.size())) return;
    auto& pack = m_dataStudioDocument.customPacks[static_cast<std::size_t>(row)];
    const auto id = m_dataStudioUi->customPackIdEdit->text().trimmed();
    const auto category = m_dataStudioUi->customPackCategoryEdit->text().trimmed();
    if (id.isEmpty() || category.isEmpty()) {
        showError(tr("L’ID du pack et sa catégorie ne peuvent pas être vides."));
        refreshDataStudio();
        return;
    }
    for (std::size_t i = 0; i < m_dataStudioDocument.customPacks.size(); ++i) {
        if (i != static_cast<std::size_t>(row) &&
            m_dataStudioDocument.customPacks[i].id == id.toStdString()) {
            showError(tr("Chaque Custom Pack doit avoir un ID unique."));
            refreshDataStudio();
            return;
        }
    }
    pack.id = id.toStdString();
    pack.category = category.toStdString();
    m_dataStudioDirty = true;
    refreshDataStudio();
}

void WinToolsMainWindow::applyDataStudioValues(int valueType) {
    const int row = m_dataStudioUi->customPackList->currentRow();
    if (row < 0 || row >= static_cast<int>(m_dataStudioDocument.customPacks.size())) return;
    auto& pack = m_dataStudioDocument.customPacks[static_cast<std::size_t>(row)];
    QTableWidget* table = valueType == 0 ? m_dataStudioUi->stringValuesTable
        : valueType == 1 ? m_dataStudioUi->floatValuesTable
                         : m_dataStudioUi->intValuesTable;
    if (valueType == 0) {
        std::map<std::string, std::string> values;
        for (int i = 0; i < table->rowCount(); ++i) {
            const auto* keyItem = table->item(i, 0);
            const auto* valueItem = table->item(i, 1);
            if (!keyItem || !valueItem || keyItem->text().trimmed().isEmpty()) {
                m_dataStudioUi->dataDocumentStatusLabel->setText(
                    tr("Les clés de Custom Pack doivent être renseignées."));
                return;
            }
            const auto key = keyItem->text().trimmed().toStdString();
            if (!values.emplace(key, valueItem->text().toStdString()).second) {
                m_dataStudioUi->dataDocumentStatusLabel->setText(
                    tr("Les clés doivent être uniques dans chaque tableau typé."));
                return;
            }
        }
        pack.strings = std::move(values);
    } else if (valueType == 1) {
        std::map<std::string, float> values;
        for (int i = 0; i < table->rowCount(); ++i) {
            const auto* keyItem = table->item(i, 0);
            const auto* valueItem = table->item(i, 1);
            bool ok = false;
            const float value = valueItem ? valueItem->text().toFloat(&ok) : 0.f;
            if (!keyItem || !valueItem || keyItem->text().trimmed().isEmpty() ||
                !ok || !std::isfinite(value)) {
                m_dataStudioUi->dataDocumentStatusLabel->setText(
                    tr("Clé requise; la valeur réelle doit être finie."));
                return;
            }
            const auto key = keyItem->text().trimmed().toStdString();
            if (!values.emplace(key, value).second) {
                m_dataStudioUi->dataDocumentStatusLabel->setText(
                    tr("Les clés doivent être uniques dans chaque tableau typé."));
                return;
            }
        }
        pack.floats = std::move(values);
    } else {
        std::map<std::string, int> values;
        for (int i = 0; i < table->rowCount(); ++i) {
            const auto* keyItem = table->item(i, 0);
            const auto* valueItem = table->item(i, 1);
            bool ok = false;
            const int value = valueItem ? valueItem->text().toInt(&ok) : 0;
            if (!keyItem || !valueItem || keyItem->text().trimmed().isEmpty() || !ok) {
                m_dataStudioUi->dataDocumentStatusLabel->setText(
                    tr("Clé requise; la valeur entière doit être un nombre entier."));
                return;
            }
            const auto key = keyItem->text().trimmed().toStdString();
            if (!values.emplace(key, value).second) {
                m_dataStudioUi->dataDocumentStatusLabel->setText(
                    tr("Les clés doivent être uniques dans chaque tableau typé."));
                return;
            }
        }
        pack.ints = std::move(values);
    }
    m_dataStudioDirty = true;
    const QString target = m_dataStudioPath.empty()
        ? tr("Nouveau document")
        : pathLabel(m_dataStudioPath);
    m_dataStudioUi->dataDocumentStatusLabel->setText(
        target + tr(" · modifications non enregistrées"));
}

void WinToolsMainWindow::addDataStudioValue(int valueType) {
    const int row = m_dataStudioUi->customPackList->currentRow();
    if (row < 0 || row >= static_cast<int>(m_dataStudioDocument.customPacks.size())) return;
    auto& pack = m_dataStudioDocument.customPacks[static_cast<std::size_t>(row)];
    int suffix = 1;
    if (valueType == 0) {
        std::string key;
        do { key = "string_" + std::to_string(suffix++); } while (pack.strings.count(key));
        pack.strings.emplace(key, "");
    } else if (valueType == 1) {
        std::string key;
        do { key = "float_" + std::to_string(suffix++); } while (pack.floats.count(key));
        pack.floats.emplace(key, 0.f);
    } else {
        std::string key;
        do { key = "int_" + std::to_string(suffix++); } while (pack.ints.count(key));
        pack.ints.emplace(key, 0);
    }
    m_dataStudioDirty = true;
    refreshDataStudio();
}

void WinToolsMainWindow::removeDataStudioValue(int valueType) {
    const int packRow = m_dataStudioUi->customPackList->currentRow();
    if (packRow < 0 || packRow >= static_cast<int>(m_dataStudioDocument.customPacks.size())) return;
    QTableWidget* table = valueType == 0 ? m_dataStudioUi->stringValuesTable
        : valueType == 1 ? m_dataStudioUi->floatValuesTable
                         : m_dataStudioUi->intValuesTable;
    const int valueRow = table->currentRow();
    if (valueRow < 0 || !table->item(valueRow, 0)) return;
    const auto key = table->item(valueRow, 0)->text().toStdString();
    auto& pack = m_dataStudioDocument.customPacks[static_cast<std::size_t>(packRow)];
    if (valueType == 0) pack.strings.erase(key);
    else if (valueType == 1) pack.floats.erase(key);
    else pack.ints.erase(key);
    m_dataStudioDirty = true;
    refreshDataStudio();
}

std::string WinToolsMainWindow::selectedFighterMove() const {
    const auto* item = m_fighterUi->fighterMoveList->currentItem();
    return item ? item->data(Qt::UserRole).toString().toStdString() : std::string{};
}

void WinToolsMainWindow::newFighterCharacter() {
    m_fighterCharacter.createEmpty();
    refreshFighterCharacter();
    navigateTo("fighter");
}

void WinToolsMainWindow::chooseFighterCharacter() {
    const auto path = QFileDialog::getOpenFileName(this, tr("Open FightingCharacter"),
        {}, tr("Character JSON (*.json);;All files (*)"));
    if (path.isEmpty()) return;
    std::string error;
    if (!m_fighterCharacter.open(pathFromQString(path), &error)) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshFighterCharacter();
    navigateTo("fighter");
}

void WinToolsMainWindow::saveFighterCharacter(bool saveAs) {
    std::string error;
    bool saved = false;
    if (saveAs || m_fighterCharacter.path().empty()) {
        const auto initial = m_fighterCharacter.path().empty()
            ? QString{} : pathLabel(m_fighterCharacter.path());
        const auto path = QFileDialog::getSaveFileName(this, tr("Save FightingCharacter"),
            initial, tr("Character JSON (*.json);;All files (*)"));
        if (path.isEmpty()) return;
        saved = m_fighterCharacter.saveAs(pathFromQString(path), &error);
    } else {
        saved = m_fighterCharacter.save(&error);
    }
    if (!saved) {
        showError(QString::fromStdString(error));
        return;
    }
    refreshFighterCharacter();
    setStatus(tr("FightingCharacter saved."));
}

void WinToolsMainWindow::applyFighterIdentity() {
    const auto id = m_fighterUi->fighterIdEdit->text().trimmed().toStdString();
    const auto name = m_fighterUi->fighterNameEdit->text().trimmed().toStdString();
    const auto displayName =
        m_fighterUi->fighterDisplayNameEdit->text().trimmed().toStdString();
    if (!m_fighterCharacter.setIdentity(id, name, displayName,
            m_fighterUi->fighterAuthorEdit->text().toStdString(),
            m_fighterUi->fighterDescriptionEdit->toPlainText().toStdString(),
            m_fighterUi->fighterSpriteSheetEdit->text().toStdString()) ||
        !m_fighterCharacter.setStats(
            m_fighterUi->fighterHealthSpinBox->value(),
            static_cast<float>(m_fighterUi->fighterWalkSpeedSpinBox->value()),
            static_cast<float>(m_fighterUi->fighterJumpSpeedSpinBox->value()),
            static_cast<float>(m_fighterUi->fighterGravitySpinBox->value()))) {
        m_fighterUi->fighterDocumentStatusLabel->setText(
            tr("Required fields must be non-empty; stats must be valid."));
        return;
    }
    refreshFighterCharacter();
}

void WinToolsMainWindow::applyFighterMove() {
    const auto id = selectedFighterMove();
    const auto& character = m_fighterCharacter.character();
    const auto found = character.moves.find(id);
    if (found == character.moves.end()) return;
    auto move = found->second;
    move.name = m_fighterUi->fighterMoveNameEdit->text().toStdString();
    move.displayName = move.name;
    move.category = m_fighterUi->fighterMoveCategoryEdit->text().toStdString();
    move.totalFrames = m_fighterUi->fighterTotalFramesSpinBox->value();
    move.startupFrames = m_fighterUi->fighterStartupFramesSpinBox->value();
    move.activeFrames = m_fighterUi->fighterActiveFramesSpinBox->value();
    move.recoveryFrames = m_fighterUi->fighterRecoveryFramesSpinBox->value();
    move.damage = m_fighterUi->fighterDamageSpinBox->value();
    move.stun = m_fighterUi->fighterStunSpinBox->value();
    move.animationId = m_fighterUi->fighterMoveAnimationEdit->text().toStdString();
    move.cancelMoveId = m_fighterUi->fighterMoveCancelEdit->text().toStdString();
    move.startSound = m_fighterUi->fighterStartSoundEdit->text().toStdString();
    move.hitSound = m_fighterUi->fighterHitSoundEdit->text().toStdString();
    move.startEffect = m_fighterUi->fighterStartEffectEdit->text().toStdString();
    move.hitEffect = m_fighterUi->fighterHitEffectEdit->text().toStdString();
    move.canCancel = m_fighterUi->fighterCanCancelCheckBox->isChecked();
    if (!m_fighterCharacter.setMove(id, move)) {
        m_fighterUi->fighterDocumentStatusLabel->setText(
            tr("Move values were rejected; correct invalid frame or damage values."));
        return;
    }
    refreshFighterCharacter();
}

void WinToolsMainWindow::refreshFighterCharacter() {
    const auto& character = m_fighterCharacter.character();
    const QSignalBlocker advancedJsonBlocker(m_fighterUi->fighterAdvancedJsonEdit);
    m_fighterUi->fighterAdvancedJsonEdit->setPlainText(
        QString::fromStdString(character.toJson().dump(2)));
    const QSignalBlocker idBlocker(m_fighterUi->fighterIdEdit);
    const QSignalBlocker nameBlocker(m_fighterUi->fighterNameEdit);
    const QSignalBlocker displayBlocker(m_fighterUi->fighterDisplayNameEdit);
    const QSignalBlocker authorBlocker(m_fighterUi->fighterAuthorEdit);
    const QSignalBlocker sheetBlocker(m_fighterUi->fighterSpriteSheetEdit);
    const QSignalBlocker descriptionBlocker(m_fighterUi->fighterDescriptionEdit);
    const QSignalBlocker healthBlocker(m_fighterUi->fighterHealthSpinBox);
    const QSignalBlocker walkBlocker(m_fighterUi->fighterWalkSpeedSpinBox);
    const QSignalBlocker jumpBlocker(m_fighterUi->fighterJumpSpeedSpinBox);
    const QSignalBlocker gravityBlocker(m_fighterUi->fighterGravitySpinBox);
    const QSignalBlocker movesBlocker(m_fighterUi->fighterMoveList);
    m_fighterUi->fighterIdEdit->setText(QString::fromStdString(character.id));
    m_fighterUi->fighterNameEdit->setText(QString::fromStdString(character.name));
    m_fighterUi->fighterDisplayNameEdit->setText(
        QString::fromStdString(character.displayName));
    m_fighterUi->fighterAuthorEdit->setText(QString::fromStdString(character.author));
    m_fighterUi->fighterSpriteSheetEdit->setText(
        QString::fromStdString(character.spriteSheet));
    m_fighterUi->fighterDescriptionEdit->setPlainText(
        QString::fromStdString(character.description));
    m_fighterUi->fighterHealthSpinBox->setValue(character.stats.health);
    m_fighterUi->fighterWalkSpeedSpinBox->setValue(character.stats.walkSpeed);
    m_fighterUi->fighterJumpSpeedSpinBox->setValue(character.stats.jumpSpeed);
    m_fighterUi->fighterGravitySpinBox->setValue(character.stats.gravity);
    const auto oldMove = selectedFighterMove();
    m_fighterUi->fighterMoveList->clear();
    std::vector<std::string> moveIds;
    moveIds.reserve(character.moves.size());
    for (const auto& entry : character.moves) moveIds.push_back(entry.first);
    std::sort(moveIds.begin(), moveIds.end());
    int selectedRow = -1;
    for (const auto& moveId : moveIds) {
        const auto& move = character.moves.at(moveId);
        auto* item = new QListWidgetItem(
            QString::fromStdString(move.displayName.empty() ? move.name : move.displayName));
        item->setData(Qt::UserRole, QString::fromStdString(moveId));
        m_fighterUi->fighterMoveList->addItem(item);
        if (moveId == oldMove) selectedRow = m_fighterUi->fighterMoveList->count() - 1;
    }
    if (selectedRow < 0 && !moveIds.empty()) selectedRow = 0;
    m_fighterUi->fighterMoveList->setCurrentRow(selectedRow);
    const auto moveId = selectedFighterMove();
    const auto moveIt = character.moves.find(moveId);
    const bool hasMove = moveIt != character.moves.end();
    m_fighterUi->fighterMoveEditorPane->setEnabled(hasMove);
    m_fighterUi->fighterColliderTabs->setEnabled(hasMove);
    {
        const QSignalBlocker timelineBlocker(m_fighterUi->fighterFrameSlider);
        m_fighterUi->fighterFrameSlider->setEnabled(hasMove);
        m_fighterUi->fighterFrameSlider->setMaximum(
            hasMove ? std::max(0, moveIt->second.totalFrames) : 0);
        m_fighterUi->fighterFrameSlider->setValue(std::clamp(
            m_fighterUi->fighterFrameSlider->value(), 0,
            m_fighterUi->fighterFrameSlider->maximum()));
    }
    if (hasMove) {
        const auto& move = moveIt->second;
        const QSignalBlocker moveNameBlocker(m_fighterUi->fighterMoveNameEdit);
        const QSignalBlocker categoryBlocker(m_fighterUi->fighterMoveCategoryEdit);
        const QSignalBlocker totalBlocker(m_fighterUi->fighterTotalFramesSpinBox);
        const QSignalBlocker startupBlocker(m_fighterUi->fighterStartupFramesSpinBox);
        const QSignalBlocker activeBlocker(m_fighterUi->fighterActiveFramesSpinBox);
        const QSignalBlocker recoveryBlocker(m_fighterUi->fighterRecoveryFramesSpinBox);
        const QSignalBlocker damageBlocker(m_fighterUi->fighterDamageSpinBox);
        const QSignalBlocker stunBlocker(m_fighterUi->fighterStunSpinBox);
        const QSignalBlocker animationBlocker(m_fighterUi->fighterMoveAnimationEdit);
        const QSignalBlocker cancelBlocker(m_fighterUi->fighterMoveCancelEdit);
        const QSignalBlocker startSoundBlocker(m_fighterUi->fighterStartSoundEdit);
        const QSignalBlocker hitSoundBlocker(m_fighterUi->fighterHitSoundEdit);
        const QSignalBlocker startEffectBlocker(m_fighterUi->fighterStartEffectEdit);
        const QSignalBlocker hitEffectBlocker(m_fighterUi->fighterHitEffectEdit);
        const QSignalBlocker canCancelBlocker(m_fighterUi->fighterCanCancelCheckBox);
        m_fighterUi->fighterMoveNameEdit->setText(QString::fromStdString(move.name));
        m_fighterUi->fighterMoveCategoryEdit->setText(
            QString::fromStdString(move.category));
        m_fighterUi->fighterTotalFramesSpinBox->setValue(move.totalFrames);
        m_fighterUi->fighterStartupFramesSpinBox->setValue(move.startupFrames);
        m_fighterUi->fighterActiveFramesSpinBox->setValue(move.activeFrames);
        m_fighterUi->fighterRecoveryFramesSpinBox->setValue(move.recoveryFrames);
        m_fighterUi->fighterDamageSpinBox->setValue(move.damage);
        m_fighterUi->fighterStunSpinBox->setValue(move.stun);
        m_fighterUi->fighterMoveAnimationEdit->setText(
            QString::fromStdString(move.animationId));
        m_fighterUi->fighterMoveCancelEdit->setText(
            QString::fromStdString(move.cancelMoveId));
        m_fighterUi->fighterStartSoundEdit->setText(
            QString::fromStdString(move.startSound));
        m_fighterUi->fighterHitSoundEdit->setText(
            QString::fromStdString(move.hitSound));
        m_fighterUi->fighterStartEffectEdit->setText(
            QString::fromStdString(move.startEffect));
        m_fighterUi->fighterHitEffectEdit->setText(
            QString::fromStdString(move.hitEffect));
        m_fighterUi->fighterCanCancelCheckBox->setChecked(move.canCancel);
        const auto populate = [](QTableWidget* table,
                                 const std::vector<win::Fighting::FighterCollider>& list) {
            const QSignalBlocker blocker(table);
            table->setRowCount(static_cast<int>(list.size()));
            for (int row = 0; row < static_cast<int>(list.size()); ++row) {
                const auto& collider = list[static_cast<std::size_t>(row)];
                const QStringList values{
                    QString::fromStdString(collider.id),
                    QString::number(collider.bounds.position.x),
                    QString::number(collider.bounds.position.y),
                    QString::number(collider.bounds.size.x),
                    QString::number(collider.bounds.size.y),
                    QString::number(collider.damage),
                    QString::number(collider.startFrame),
                    QString::number(collider.endFrame)};
                for (int column = 0; column < values.size(); ++column) {
                    auto* item = new QTableWidgetItem(values[column]);
                    if (column == 0) item->setFlags(item->flags() & ~Qt::ItemIsEditable);
                    table->setItem(row, column, item);
                }
            }
        };
        populate(m_fighterUi->fighterHitboxTable, move.hitboxes);
        populate(m_fighterUi->fighterHurtboxTable, move.hurtboxes);
        populate(m_fighterUi->fighterPushboxTable, move.pushboxes);
    }
    const QString documentName = m_fighterCharacter.path().empty()
        ? tr("Unsaved FightingCharacter")
        : pathLabel(m_fighterCharacter.path());
    m_fighterUi->fighterDocumentStatusLabel->setText(
        documentName + (m_fighterCharacter.isDirty() ? tr(" · modified") : QString{}));
    refreshFighterPreview();
}

void WinToolsMainWindow::applyFighterAdvancedJson() {
    try {
        const auto json = nlohmann::json::parse(
            m_fighterUi->fighterAdvancedJsonEdit->toPlainText().toStdString());
        std::string error;
        if (!m_fighterCharacter.replaceFromJson(json, &error)) {
            m_fighterUi->fighterDocumentStatusLabel->setText(
                QString::fromStdString(error));
            return;
        }
        refreshFighterCharacter();
        m_fighterUi->fighterDocumentStatusLabel->setText(
            tr("Full CharacterData validated and applied."));
    } catch (const nlohmann::json::exception& exception) {
        m_fighterUi->fighterDocumentStatusLabel->setText(
            tr("Invalid CharacterData JSON: %1")
                .arg(QString::fromUtf8(exception.what())));
    }
}

void WinToolsMainWindow::applyFighterColliders(win::Fighting::HitboxType type) {
    const auto moveId = selectedFighterMove();
    const auto& character = m_fighterCharacter.character();
    const auto moveIt = character.moves.find(moveId);
    if (moveIt == character.moves.end()) return;
    QTableWidget* table = type == win::Fighting::HitboxType::Hitbox
        ? m_fighterUi->fighterHitboxTable
        : type == win::Fighting::HitboxType::Hurtbox
            ? m_fighterUi->fighterHurtboxTable : m_fighterUi->fighterPushboxTable;
    const auto& list = type == win::Fighting::HitboxType::Hitbox
        ? moveIt->second.hitboxes
        : type == win::Fighting::HitboxType::Hurtbox
            ? moveIt->second.hurtboxes : moveIt->second.pushboxes;
    if (table->rowCount() != static_cast<int>(list.size())) return;
    auto parseFloat = [table](int row, int column, float& value) {
        bool ok = false;
        const auto* item = table->item(row, column);
        value = item ? item->text().toFloat(&ok) : 0.f;
        return item && ok && std::isfinite(value);
    };
    for (int row = 0; row < table->rowCount(); ++row) {
        auto collider = list[static_cast<std::size_t>(row)];
        const auto* idItem = table->item(row, 0);
        float x = 0.f, y = 0.f, width = 0.f, height = 0.f;
        if (!idItem || !parseFloat(row, 1, x) || !parseFloat(row, 2, y) ||
            !parseFloat(row, 3, width) || !parseFloat(row, 4, height)) {
            m_fighterUi->fighterDocumentStatusLabel->setText(
                tr("Collider fields must be valid finite numbers."));
            return;
        }
        bool damageOk = false, startOk = false, endOk = false;
        const int damage = table->item(row, 5)
            ? table->item(row, 5)->text().toInt(&damageOk) : 0;
        const int start = table->item(row, 6)
            ? table->item(row, 6)->text().toInt(&startOk) : 0;
        const int end = table->item(row, 7)
            ? table->item(row, 7)->text().toInt(&endOk) : 0;
        if (!damageOk || !startOk || !endOk) {
            m_fighterUi->fighterDocumentStatusLabel->setText(
                tr("Damage and frame bounds must be integers."));
            return;
        }
        collider.id = idItem->text().toStdString();
        collider.bounds = {{x, y}, {width, height}};
        collider.damage = damage;
        collider.startFrame = start;
        collider.endFrame = end;
        if (!m_fighterCharacter.setCollider(moveId, type,
                static_cast<std::size_t>(row), collider)) {
            m_fighterUi->fighterDocumentStatusLabel->setText(
                tr("Collider requires positive size, valid frame bounds, and non-negative damage."));
            return;
        }
    }
    refreshFighterCharacter();
}

void WinToolsMainWindow::addFighterCollider(win::Fighting::HitboxType type) {
    if (!m_fighterCharacter.addCollider(selectedFighterMove(), type)) return;
    refreshFighterCharacter();
}

void WinToolsMainWindow::removeFighterCollider(win::Fighting::HitboxType type) {
    const auto moveId = selectedFighterMove();
    QTableWidget* table = type == win::Fighting::HitboxType::Hitbox
        ? m_fighterUi->fighterHitboxTable
        : type == win::Fighting::HitboxType::Hurtbox
            ? m_fighterUi->fighterHurtboxTable : m_fighterUi->fighterPushboxTable;
    const int row = table->currentRow();
    if (row >= 0 && m_fighterCharacter.removeCollider(
            moveId, type, static_cast<std::size_t>(row)))
        refreshFighterCharacter();
}

void WinToolsMainWindow::refreshFighterPreview() {
    m_fighterScene->clear();
    m_fighterScene->setSceneRect(-160.f, -120.f, 320.f, 240.f);
    m_fighterScene->addLine(-160.f, 0.f, 160.f, 0.f, QPen(QColor("#607080")));
    m_fighterScene->addLine(0.f, -120.f, 0.f, 120.f, QPen(QColor("#607080")));
    const auto moveId = selectedFighterMove();
    const auto& moves = m_fighterCharacter.character().moves;
    const auto move = moves.find(moveId);
    if (move == moves.end()) {
        m_fighterUi->fighterFrameStatusLabel->setText(tr("0 / 0"));
        m_fighterUi->fighterPreviewStatusLabel->setText(
            tr("Add or select a move to inspect its local-space boxes."));
        return;
    }
    const int frame = m_fighterUi->fighterFrameSlider->value();
    m_fighterUi->fighterFrameStatusLabel->setText(
        QStringLiteral("%1 / %2").arg(frame).arg(move->second.totalFrames));
    const auto draw = [this](const auto& colliders, const QColor& color) {
        for (const auto& collider : colliders) {
            const int frame = m_fighterUi->fighterFrameSlider->value();
            if (!collider.active || frame < collider.startFrame ||
                frame > collider.endFrame) continue;
            const auto& bounds = collider.bounds;
            m_fighterScene->addRect(
                bounds.position.x + collider.offset.x,
                bounds.position.y + collider.offset.y,
                bounds.size.x, bounds.size.y,
                QPen(color, 2), QBrush(QColor(color.red(), color.green(),
                                                color.blue(), 48)));
            auto* label = m_fighterScene->addText(QString::fromStdString(collider.id));
            label->setDefaultTextColor(color);
            label->setPos(bounds.position.x + collider.offset.x,
                          bounds.position.y + collider.offset.y);
        }
    };
    draw(move->second.hurtboxes, QColor("#42d392"));
    draw(move->second.pushboxes, QColor("#58a6ff"));
    draw(move->second.hitboxes, QColor("#ff6b6b"));
    m_fighterUi->fighterPreviewStatusLabel->setText(
        tr("Local-space boxes active at frame %1; combat simulation is not included.")
            .arg(frame));
}

void WinToolsMainWindow::refreshGameDataPage(int kind) {
    if (!m_gameDataUi) return;
    QListWidget* list = kind == 0 ? m_gameDataUi->dialogueObjectList
        : kind == 1 ? m_gameDataUi->questObjectList
        : kind == 2 ? m_gameDataUi->achievementObjectList
        : kind == 3 ? m_gameDataUi->transitionObjectList
        : kind == 4 ? m_gameDataUi->lightNovelCharacterList
                    : m_gameDataUi->lightNovelSceneList;
    QPlainTextEdit* editor = kind == 0 ? m_gameDataUi->dialogueJsonEdit
        : kind == 1 ? m_gameDataUi->questJsonEdit
        : kind == 2 ? m_gameDataUi->achievementJsonEdit
        : kind == 3 ? m_gameDataUi->transitionJsonEdit
        : kind == 4 ? m_gameDataUi->lightNovelCharacterJsonEdit
                    : m_gameDataUi->lightNovelSceneJsonEdit;
    const int selected = list->currentRow();
    const QSignalBlocker listBlocker(list);
    list->clear();
    if (kind == 0) {
        for (const auto& node : m_dataStudioDocument.dialogues)
            list->addItem(QStringLiteral("%1 · %2").arg(
                QString::fromStdString(node.id), QString::fromStdString(node.speaker)));
    } else if (kind == 1) {
        for (const auto& quest : m_dataStudioDocument.quests)
            list->addItem(QStringLiteral("%1 · %2").arg(
                QString::fromStdString(quest.id), QString::fromStdString(quest.title)));
    } else if (kind == 2) {
        for (const auto& achievement : m_dataStudioDocument.achievements)
            list->addItem(QStringLiteral("%1 · %2").arg(
                QString::fromStdString(achievement.id),
                QString::fromStdString(achievement.name)));
    } else if (kind == 3) {
        for (const auto& transition : m_dataStudioDocument.transitions)
            list->addItem(QString::fromStdString(transition.id));
    } else if (kind == 4) {
        for (const auto& character : m_dataStudioDocument.lnCharacters)
            list->addItem(QStringLiteral("%1 · %2").arg(
                QString::fromStdString(character.id),
                QString::fromStdString(character.displayName)));
    } else {
        for (const auto& scene : m_dataStudioDocument.lnScenes)
            list->addItem(QStringLiteral("%1 · %2").arg(
                QString::fromStdString(scene.id), QString::fromStdString(scene.title)));
    }
    if (list->count() > 0) list->setCurrentRow(std::clamp(selected, 0, list->count() - 1));
    const int row = list->currentRow();
    editor->setEnabled(row >= 0);
    QPushButton* removeButton = kind == 0 ? m_gameDataUi->removeDialogueObjectButton
        : kind == 1 ? m_gameDataUi->removeQuestObjectButton
        : kind == 2 ? m_gameDataUi->removeAchievementObjectButton
        : kind == 3 ? m_gameDataUi->removeTransitionObjectButton
        : kind == 4 ? m_gameDataUi->removeLightNovelCharacterButton
                    : m_gameDataUi->removeLightNovelSceneButton;
    QPushButton* applyButton = kind == 0 ? m_gameDataUi->applyDialogueJsonButton
        : kind == 1 ? m_gameDataUi->applyQuestJsonButton
        : kind == 2 ? m_gameDataUi->applyAchievementJsonButton
        : kind == 3 ? m_gameDataUi->applyTransitionJsonButton
        : kind == 4 ? m_gameDataUi->applyLightNovelCharacterJsonButton
                    : m_gameDataUi->applyLightNovelSceneJsonButton;
    removeButton->setEnabled(row >= 0);
    applyButton->setEnabled(row >= 0);
    if (row < 0) {
        const QSignalBlocker editorBlocker(editor);
        editor->clear();
        return;
    }
    const char* key = kind == 0 ? "dialogues" : kind == 1 ? "quests"
        : kind == 2 ? "achievements" : kind == 3 ? "transitions"
        : kind == 4 ? "ln_characters" : "ln_scenes";
    const auto json = m_dataStudioDocument.toJson();
    const QSignalBlocker editorBlocker(editor);
    editor->setPlainText(QString::fromStdString(json.at(key).at(row).dump(2)));
    m_gameDataUi->gameDataStatusLabel->setText(
        m_dataStudioPath.empty() ? tr("Unsaved document · edits are shared with Data Studio.")
            : pathLabel(m_dataStudioPath) +
                (m_dataStudioDirty ? tr(" · unsaved changes") : QString{}));
}

void WinToolsMainWindow::applyGameDataJson(int kind) {
    QListWidget* list = kind == 0 ? m_gameDataUi->dialogueObjectList
        : kind == 1 ? m_gameDataUi->questObjectList
        : kind == 2 ? m_gameDataUi->achievementObjectList
        : kind == 3 ? m_gameDataUi->transitionObjectList
        : kind == 4 ? m_gameDataUi->lightNovelCharacterList
                    : m_gameDataUi->lightNovelSceneList;
    QPlainTextEdit* editor = kind == 0 ? m_gameDataUi->dialogueJsonEdit
        : kind == 1 ? m_gameDataUi->questJsonEdit
        : kind == 2 ? m_gameDataUi->achievementJsonEdit
        : kind == 3 ? m_gameDataUi->transitionJsonEdit
        : kind == 4 ? m_gameDataUi->lightNovelCharacterJsonEdit
                    : m_gameDataUi->lightNovelSceneJsonEdit;
    const int row = list->currentRow();
    if (row < 0) return;
    const char* key = kind == 0 ? "dialogues" : kind == 1 ? "quests"
        : kind == 2 ? "achievements" : kind == 3 ? "transitions"
        : kind == 4 ? "ln_characters" : "ln_scenes";
    try {
        auto root = m_dataStudioDocument.toJson();
        root.at(key).at(row) = nlohmann::json::parse(
            editor->toPlainText().toStdString());
        win::tools::DataStudioDocument validated;
        std::string error;
        if (!validated.fromJson(root, &error)) {
            m_gameDataUi->gameDataStatusLabel->setText(QString::fromStdString(error));
            return;
        }
        m_dataStudioDocument = std::move(validated);
        m_dataStudioDirty = true;
        refreshDataStudio();
        refreshGameDataPage(kind);
        m_gameDataUi->gameDataStatusLabel->setText(
            tr("Object validated and applied to the shared .wtdata.json document."));
    } catch (const nlohmann::json::exception& exception) {
        m_gameDataUi->gameDataStatusLabel->setText(
            tr("Invalid JSON: %1").arg(QString::fromUtf8(exception.what())));
    }
}

void WinToolsMainWindow::addGameDataObject(int kind) {
    if (kind == 0) {
        win::tools::DSDialogueNode node;
        node.id = "node_" + std::to_string(m_dataStudioDocument.dialogues.size() + 1);
        m_dataStudioDocument.dialogues.push_back(std::move(node));
    } else if (kind == 1) {
        win::tools::DSQuest quest;
        quest.id = "quest_" + std::to_string(m_dataStudioDocument.quests.size() + 1);
        m_dataStudioDocument.quests.push_back(std::move(quest));
    } else if (kind == 2) {
        win::tools::DSAchievement achievement;
        achievement.id = "achievement_" +
            std::to_string(m_dataStudioDocument.achievements.size() + 1);
        m_dataStudioDocument.achievements.push_back(std::move(achievement));
    } else if (kind == 3) {
        win::tools::DSTransitionPreset transition;
        transition.id = "transition_" +
            std::to_string(m_dataStudioDocument.transitions.size() + 1);
        m_dataStudioDocument.transitions.push_back(std::move(transition));
    } else if (kind == 4) {
        win::tools::DSLNCharDef character;
        character.id = "ln_character_" +
            std::to_string(m_dataStudioDocument.lnCharacters.size() + 1);
        m_dataStudioDocument.lnCharacters.push_back(std::move(character));
    } else {
        win::tools::DSLNScene scene;
        scene.id = "ln_scene_" +
            std::to_string(m_dataStudioDocument.lnScenes.size() + 1);
        scene.lines.emplace_back();
        m_dataStudioDocument.lnScenes.push_back(std::move(scene));
    }
    m_dataStudioDirty = true;
    refreshDataStudio();
    refreshGameDataPage(kind);
    QListWidget* list = kind == 0 ? m_gameDataUi->dialogueObjectList
        : kind == 1 ? m_gameDataUi->questObjectList
        : kind == 2 ? m_gameDataUi->achievementObjectList
        : kind == 3 ? m_gameDataUi->transitionObjectList
        : kind == 4 ? m_gameDataUi->lightNovelCharacterList
                    : m_gameDataUi->lightNovelSceneList;
    list->setCurrentRow(list->count() - 1);
}

void WinToolsMainWindow::removeGameDataObject(int kind) {
    QListWidget* list = kind == 0 ? m_gameDataUi->dialogueObjectList
        : kind == 1 ? m_gameDataUi->questObjectList
        : kind == 2 ? m_gameDataUi->achievementObjectList
                    : m_gameDataUi->transitionObjectList;
    const int row = list->currentRow();
    if (row < 0) return;
    if (kind == 0 && row < static_cast<int>(m_dataStudioDocument.dialogues.size()))
        m_dataStudioDocument.dialogues.erase(m_dataStudioDocument.dialogues.begin() + row);
    else if (kind == 1 && row < static_cast<int>(m_dataStudioDocument.quests.size()))
        m_dataStudioDocument.quests.erase(m_dataStudioDocument.quests.begin() + row);
    else if (kind == 2 && row < static_cast<int>(m_dataStudioDocument.achievements.size()))
        m_dataStudioDocument.achievements.erase(
            m_dataStudioDocument.achievements.begin() + row);
    else if (kind == 3 && row < static_cast<int>(m_dataStudioDocument.transitions.size()))
        m_dataStudioDocument.transitions.erase(
            m_dataStudioDocument.transitions.begin() + row);
    else if (kind == 4 && row < static_cast<int>(m_dataStudioDocument.lnCharacters.size()))
        m_dataStudioDocument.lnCharacters.erase(
            m_dataStudioDocument.lnCharacters.begin() + row);
    else if (kind == 5 && row < static_cast<int>(m_dataStudioDocument.lnScenes.size()))
        m_dataStudioDocument.lnScenes.erase(
            m_dataStudioDocument.lnScenes.begin() + row);
    else return;
    m_dataStudioDirty = true;
    refreshDataStudio();
    refreshGameDataPage(kind);
}

void WinToolsMainWindow::showError(const QString& message) {
    QMessageBox::critical(this, tr("WinTools"), message);
    setStatus(message);
}

void WinToolsMainWindow::setStatus(const QString& message) {
    statusBar()->showMessage(message, 6000);
}

} // namespace win::tools::qt
