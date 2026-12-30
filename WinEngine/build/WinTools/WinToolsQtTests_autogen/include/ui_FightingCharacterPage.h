/********************************************************************************
** Form generated from reading UI file 'FightingCharacterPage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_FIGHTINGCHARACTERPAGE_H
#define UI_FIGHTINGCHARACTERPAGE_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_FightingCharacterPage
{
public:
    QVBoxLayout *fighterPageLayout;
    QHBoxLayout *fighterToolbar;
    QPushButton *newFighterButton;
    QPushButton *openFighterButton;
    QPushButton *saveFighterButton;
    QPushButton *saveAsFighterButton;
    QLabel *fighterDocumentStatusLabel;
    QTabWidget *fighterWorkspaceTabs;
    QWidget *fighterIdentityTab;
    QVBoxLayout *fighterIdentityLayout;
    QFormLayout *fighterIdentityForm;
    QLabel *fighterIdLabel;
    QLineEdit *fighterIdEdit;
    QLabel *fighterNameLabel;
    QLineEdit *fighterNameEdit;
    QLabel *fighterDisplayNameLabel;
    QLineEdit *fighterDisplayNameEdit;
    QLabel *fighterAuthorLabel;
    QLineEdit *fighterAuthorEdit;
    QLabel *fighterSpriteSheetLabel;
    QLineEdit *fighterSpriteSheetEdit;
    QLabel *fighterDescriptionLabel;
    QPlainTextEdit *fighterDescriptionEdit;
    QGroupBox *fighterStatsGroup;
    QFormLayout *fighterStatsForm;
    QLabel *fighterHealthLabel;
    QSpinBox *fighterHealthSpinBox;
    QLabel *fighterWalkSpeedLabel;
    QDoubleSpinBox *fighterWalkSpeedSpinBox;
    QLabel *fighterJumpSpeedLabel;
    QDoubleSpinBox *fighterJumpSpeedSpinBox;
    QLabel *fighterGravityLabel;
    QDoubleSpinBox *fighterGravitySpinBox;
    QWidget *fighterMovesTab;
    QVBoxLayout *fighterMovesLayout;
    QSplitter *fighterMoveSplitter;
    QWidget *fighterMoveListPane;
    QVBoxLayout *fighterMoveListLayout;
    QLabel *fighterMoveListTitle;
    QListWidget *fighterMoveList;
    QHBoxLayout *fighterMoveListActions;
    QPushButton *addFighterMoveButton;
    QPushButton *removeFighterMoveButton;
    QWidget *fighterMoveEditorPane;
    QVBoxLayout *fighterMoveEditorLayout;
    QFormLayout *fighterMoveForm;
    QLabel *fighterMoveNameLabel;
    QLineEdit *fighterMoveNameEdit;
    QLabel *fighterMoveCategoryLabel;
    QLineEdit *fighterMoveCategoryEdit;
    QLabel *fighterMoveFramesLabel;
    QHBoxLayout *fighterMoveFrames;
    QSpinBox *fighterTotalFramesSpinBox;
    QSpinBox *fighterStartupFramesSpinBox;
    QSpinBox *fighterActiveFramesSpinBox;
    QSpinBox *fighterRecoveryFramesSpinBox;
    QLabel *fighterMoveDamageLabel;
    QHBoxLayout *fighterMoveDamage;
    QSpinBox *fighterDamageSpinBox;
    QSpinBox *fighterStunSpinBox;
    QLabel *fighterMoveAnimationLabel;
    QLineEdit *fighterMoveAnimationEdit;
    QLabel *fighterMoveCancelLabel;
    QLineEdit *fighterMoveCancelEdit;
    QLabel *fighterMoveLinksLabel;
    QGridLayout *fighterMoveLinks;
    QLineEdit *fighterStartSoundEdit;
    QLineEdit *fighterHitSoundEdit;
    QLineEdit *fighterStartEffectEdit;
    QLineEdit *fighterHitEffectEdit;
    QLabel *fighterCanCancelLabel;
    QCheckBox *fighterCanCancelCheckBox;
    QTabWidget *fighterColliderTabs;
    QWidget *fighterHitboxTab;
    QVBoxLayout *fighterHitboxLayout;
    QTableWidget *fighterHitboxTable;
    QHBoxLayout *fighterHitboxActions;
    QPushButton *addFighterHitboxButton;
    QPushButton *removeFighterHitboxButton;
    QWidget *fighterHurtboxTab;
    QVBoxLayout *fighterHurtboxLayout;
    QTableWidget *fighterHurtboxTable;
    QHBoxLayout *fighterHurtboxActions;
    QPushButton *addFighterHurtboxButton;
    QPushButton *removeFighterHurtboxButton;
    QWidget *fighterPushboxTab;
    QVBoxLayout *fighterPushboxLayout;
    QTableWidget *fighterPushboxTable;
    QHBoxLayout *fighterPushboxActions;
    QPushButton *addFighterPushboxButton;
    QPushButton *removeFighterPushboxButton;
    QLabel *fighterPreviewNoteLabel;
    QWidget *fighterPreviewTab;
    QVBoxLayout *fighterPreviewLayout;
    QWidget *fighterPreviewHost;
    QHBoxLayout *fighterTimelineLayout;
    QLabel *fighterFrameLabel;
    QSlider *fighterFrameSlider;
    QLabel *fighterFrameStatusLabel;
    QLabel *fighterPreviewStatusLabel;
    QWidget *fighterAdvancedJsonTab;
    QVBoxLayout *fighterAdvancedJsonLayout;
    QLabel *fighterAdvancedJsonHelp;
    QPlainTextEdit *fighterAdvancedJsonEdit;
    QPushButton *applyFighterAdvancedJsonButton;

    void setupUi(QWidget *FightingCharacterPage)
    {
        if (FightingCharacterPage->objectName().isEmpty())
            FightingCharacterPage->setObjectName("FightingCharacterPage");
        fighterPageLayout = new QVBoxLayout(FightingCharacterPage);
        fighterPageLayout->setObjectName("fighterPageLayout");
        fighterToolbar = new QHBoxLayout();
        fighterToolbar->setObjectName("fighterToolbar");
        newFighterButton = new QPushButton(FightingCharacterPage);
        newFighterButton->setObjectName("newFighterButton");

        fighterToolbar->addWidget(newFighterButton);

        openFighterButton = new QPushButton(FightingCharacterPage);
        openFighterButton->setObjectName("openFighterButton");

        fighterToolbar->addWidget(openFighterButton);

        saveFighterButton = new QPushButton(FightingCharacterPage);
        saveFighterButton->setObjectName("saveFighterButton");

        fighterToolbar->addWidget(saveFighterButton);

        saveAsFighterButton = new QPushButton(FightingCharacterPage);
        saveAsFighterButton->setObjectName("saveAsFighterButton");

        fighterToolbar->addWidget(saveAsFighterButton);

        fighterDocumentStatusLabel = new QLabel(FightingCharacterPage);
        fighterDocumentStatusLabel->setObjectName("fighterDocumentStatusLabel");

        fighterToolbar->addWidget(fighterDocumentStatusLabel);


        fighterPageLayout->addLayout(fighterToolbar);

        fighterWorkspaceTabs = new QTabWidget(FightingCharacterPage);
        fighterWorkspaceTabs->setObjectName("fighterWorkspaceTabs");
        fighterIdentityTab = new QWidget();
        fighterIdentityTab->setObjectName("fighterIdentityTab");
        fighterIdentityLayout = new QVBoxLayout(fighterIdentityTab);
        fighterIdentityLayout->setObjectName("fighterIdentityLayout");
        fighterIdentityForm = new QFormLayout();
        fighterIdentityForm->setObjectName("fighterIdentityForm");
        fighterIdLabel = new QLabel(fighterIdentityTab);
        fighterIdLabel->setObjectName("fighterIdLabel");

        fighterIdentityForm->setWidget(0, QFormLayout::ItemRole::LabelRole, fighterIdLabel);

        fighterIdEdit = new QLineEdit(fighterIdentityTab);
        fighterIdEdit->setObjectName("fighterIdEdit");

        fighterIdentityForm->setWidget(0, QFormLayout::ItemRole::FieldRole, fighterIdEdit);

        fighterNameLabel = new QLabel(fighterIdentityTab);
        fighterNameLabel->setObjectName("fighterNameLabel");

        fighterIdentityForm->setWidget(1, QFormLayout::ItemRole::LabelRole, fighterNameLabel);

        fighterNameEdit = new QLineEdit(fighterIdentityTab);
        fighterNameEdit->setObjectName("fighterNameEdit");

        fighterIdentityForm->setWidget(1, QFormLayout::ItemRole::FieldRole, fighterNameEdit);

        fighterDisplayNameLabel = new QLabel(fighterIdentityTab);
        fighterDisplayNameLabel->setObjectName("fighterDisplayNameLabel");

        fighterIdentityForm->setWidget(2, QFormLayout::ItemRole::LabelRole, fighterDisplayNameLabel);

        fighterDisplayNameEdit = new QLineEdit(fighterIdentityTab);
        fighterDisplayNameEdit->setObjectName("fighterDisplayNameEdit");

        fighterIdentityForm->setWidget(2, QFormLayout::ItemRole::FieldRole, fighterDisplayNameEdit);

        fighterAuthorLabel = new QLabel(fighterIdentityTab);
        fighterAuthorLabel->setObjectName("fighterAuthorLabel");

        fighterIdentityForm->setWidget(3, QFormLayout::ItemRole::LabelRole, fighterAuthorLabel);

        fighterAuthorEdit = new QLineEdit(fighterIdentityTab);
        fighterAuthorEdit->setObjectName("fighterAuthorEdit");

        fighterIdentityForm->setWidget(3, QFormLayout::ItemRole::FieldRole, fighterAuthorEdit);

        fighterSpriteSheetLabel = new QLabel(fighterIdentityTab);
        fighterSpriteSheetLabel->setObjectName("fighterSpriteSheetLabel");

        fighterIdentityForm->setWidget(4, QFormLayout::ItemRole::LabelRole, fighterSpriteSheetLabel);

        fighterSpriteSheetEdit = new QLineEdit(fighterIdentityTab);
        fighterSpriteSheetEdit->setObjectName("fighterSpriteSheetEdit");

        fighterIdentityForm->setWidget(4, QFormLayout::ItemRole::FieldRole, fighterSpriteSheetEdit);

        fighterDescriptionLabel = new QLabel(fighterIdentityTab);
        fighterDescriptionLabel->setObjectName("fighterDescriptionLabel");

        fighterIdentityForm->setWidget(5, QFormLayout::ItemRole::LabelRole, fighterDescriptionLabel);

        fighterDescriptionEdit = new QPlainTextEdit(fighterIdentityTab);
        fighterDescriptionEdit->setObjectName("fighterDescriptionEdit");

        fighterIdentityForm->setWidget(5, QFormLayout::ItemRole::FieldRole, fighterDescriptionEdit);


        fighterIdentityLayout->addLayout(fighterIdentityForm);

        fighterStatsGroup = new QGroupBox(fighterIdentityTab);
        fighterStatsGroup->setObjectName("fighterStatsGroup");
        fighterStatsForm = new QFormLayout(fighterStatsGroup);
        fighterStatsForm->setObjectName("fighterStatsForm");
        fighterHealthLabel = new QLabel(fighterStatsGroup);
        fighterHealthLabel->setObjectName("fighterHealthLabel");

        fighterStatsForm->setWidget(0, QFormLayout::ItemRole::LabelRole, fighterHealthLabel);

        fighterHealthSpinBox = new QSpinBox(fighterStatsGroup);
        fighterHealthSpinBox->setObjectName("fighterHealthSpinBox");
        fighterHealthSpinBox->setMinimum(1);
        fighterHealthSpinBox->setMaximum(1000000);
        fighterHealthSpinBox->setValue(1000);

        fighterStatsForm->setWidget(0, QFormLayout::ItemRole::FieldRole, fighterHealthSpinBox);

        fighterWalkSpeedLabel = new QLabel(fighterStatsGroup);
        fighterWalkSpeedLabel->setObjectName("fighterWalkSpeedLabel");

        fighterStatsForm->setWidget(1, QFormLayout::ItemRole::LabelRole, fighterWalkSpeedLabel);

        fighterWalkSpeedSpinBox = new QDoubleSpinBox(fighterStatsGroup);
        fighterWalkSpeedSpinBox->setObjectName("fighterWalkSpeedSpinBox");
        fighterWalkSpeedSpinBox->setMaximum(10000.000000000000000);
        fighterWalkSpeedSpinBox->setValue(3.000000000000000);

        fighterStatsForm->setWidget(1, QFormLayout::ItemRole::FieldRole, fighterWalkSpeedSpinBox);

        fighterJumpSpeedLabel = new QLabel(fighterStatsGroup);
        fighterJumpSpeedLabel->setObjectName("fighterJumpSpeedLabel");

        fighterStatsForm->setWidget(2, QFormLayout::ItemRole::LabelRole, fighterJumpSpeedLabel);

        fighterJumpSpeedSpinBox = new QDoubleSpinBox(fighterStatsGroup);
        fighterJumpSpeedSpinBox->setObjectName("fighterJumpSpeedSpinBox");
        fighterJumpSpeedSpinBox->setMaximum(10000.000000000000000);
        fighterJumpSpeedSpinBox->setValue(12.000000000000000);

        fighterStatsForm->setWidget(2, QFormLayout::ItemRole::FieldRole, fighterJumpSpeedSpinBox);

        fighterGravityLabel = new QLabel(fighterStatsGroup);
        fighterGravityLabel->setObjectName("fighterGravityLabel");

        fighterStatsForm->setWidget(3, QFormLayout::ItemRole::LabelRole, fighterGravityLabel);

        fighterGravitySpinBox = new QDoubleSpinBox(fighterStatsGroup);
        fighterGravitySpinBox->setObjectName("fighterGravitySpinBox");
        fighterGravitySpinBox->setMinimum(-10000.000000000000000);
        fighterGravitySpinBox->setMaximum(10000.000000000000000);
        fighterGravitySpinBox->setValue(0.800000000000000);

        fighterStatsForm->setWidget(3, QFormLayout::ItemRole::FieldRole, fighterGravitySpinBox);


        fighterIdentityLayout->addWidget(fighterStatsGroup);

        fighterWorkspaceTabs->addTab(fighterIdentityTab, QString());
        fighterMovesTab = new QWidget();
        fighterMovesTab->setObjectName("fighterMovesTab");
        fighterMovesLayout = new QVBoxLayout(fighterMovesTab);
        fighterMovesLayout->setObjectName("fighterMovesLayout");
        fighterMoveSplitter = new QSplitter(fighterMovesTab);
        fighterMoveSplitter->setObjectName("fighterMoveSplitter");
        fighterMoveSplitter->setOrientation(Qt::Horizontal);
        fighterMoveListPane = new QWidget(fighterMoveSplitter);
        fighterMoveListPane->setObjectName("fighterMoveListPane");
        fighterMoveListLayout = new QVBoxLayout(fighterMoveListPane);
        fighterMoveListLayout->setObjectName("fighterMoveListLayout");
        fighterMoveListTitle = new QLabel(fighterMoveListPane);
        fighterMoveListTitle->setObjectName("fighterMoveListTitle");

        fighterMoveListLayout->addWidget(fighterMoveListTitle);

        fighterMoveList = new QListWidget(fighterMoveListPane);
        fighterMoveList->setObjectName("fighterMoveList");

        fighterMoveListLayout->addWidget(fighterMoveList);

        fighterMoveListActions = new QHBoxLayout();
        fighterMoveListActions->setObjectName("fighterMoveListActions");
        addFighterMoveButton = new QPushButton(fighterMoveListPane);
        addFighterMoveButton->setObjectName("addFighterMoveButton");

        fighterMoveListActions->addWidget(addFighterMoveButton);

        removeFighterMoveButton = new QPushButton(fighterMoveListPane);
        removeFighterMoveButton->setObjectName("removeFighterMoveButton");

        fighterMoveListActions->addWidget(removeFighterMoveButton);


        fighterMoveListLayout->addLayout(fighterMoveListActions);

        fighterMoveSplitter->addWidget(fighterMoveListPane);
        fighterMoveEditorPane = new QWidget(fighterMoveSplitter);
        fighterMoveEditorPane->setObjectName("fighterMoveEditorPane");
        fighterMoveEditorLayout = new QVBoxLayout(fighterMoveEditorPane);
        fighterMoveEditorLayout->setObjectName("fighterMoveEditorLayout");
        fighterMoveForm = new QFormLayout();
        fighterMoveForm->setObjectName("fighterMoveForm");
        fighterMoveNameLabel = new QLabel(fighterMoveEditorPane);
        fighterMoveNameLabel->setObjectName("fighterMoveNameLabel");

        fighterMoveForm->setWidget(0, QFormLayout::ItemRole::LabelRole, fighterMoveNameLabel);

        fighterMoveNameEdit = new QLineEdit(fighterMoveEditorPane);
        fighterMoveNameEdit->setObjectName("fighterMoveNameEdit");

        fighterMoveForm->setWidget(0, QFormLayout::ItemRole::FieldRole, fighterMoveNameEdit);

        fighterMoveCategoryLabel = new QLabel(fighterMoveEditorPane);
        fighterMoveCategoryLabel->setObjectName("fighterMoveCategoryLabel");

        fighterMoveForm->setWidget(1, QFormLayout::ItemRole::LabelRole, fighterMoveCategoryLabel);

        fighterMoveCategoryEdit = new QLineEdit(fighterMoveEditorPane);
        fighterMoveCategoryEdit->setObjectName("fighterMoveCategoryEdit");

        fighterMoveForm->setWidget(1, QFormLayout::ItemRole::FieldRole, fighterMoveCategoryEdit);

        fighterMoveFramesLabel = new QLabel(fighterMoveEditorPane);
        fighterMoveFramesLabel->setObjectName("fighterMoveFramesLabel");

        fighterMoveForm->setWidget(2, QFormLayout::ItemRole::LabelRole, fighterMoveFramesLabel);

        fighterMoveFrames = new QHBoxLayout();
        fighterMoveFrames->setObjectName("fighterMoveFrames");
        fighterTotalFramesSpinBox = new QSpinBox(fighterMoveEditorPane);
        fighterTotalFramesSpinBox->setObjectName("fighterTotalFramesSpinBox");
        fighterTotalFramesSpinBox->setMaximum(10000);

        fighterMoveFrames->addWidget(fighterTotalFramesSpinBox);

        fighterStartupFramesSpinBox = new QSpinBox(fighterMoveEditorPane);
        fighterStartupFramesSpinBox->setObjectName("fighterStartupFramesSpinBox");
        fighterStartupFramesSpinBox->setMaximum(10000);

        fighterMoveFrames->addWidget(fighterStartupFramesSpinBox);

        fighterActiveFramesSpinBox = new QSpinBox(fighterMoveEditorPane);
        fighterActiveFramesSpinBox->setObjectName("fighterActiveFramesSpinBox");
        fighterActiveFramesSpinBox->setMaximum(10000);

        fighterMoveFrames->addWidget(fighterActiveFramesSpinBox);

        fighterRecoveryFramesSpinBox = new QSpinBox(fighterMoveEditorPane);
        fighterRecoveryFramesSpinBox->setObjectName("fighterRecoveryFramesSpinBox");
        fighterRecoveryFramesSpinBox->setMaximum(10000);

        fighterMoveFrames->addWidget(fighterRecoveryFramesSpinBox);


        fighterMoveForm->setLayout(2, QFormLayout::ItemRole::FieldRole, fighterMoveFrames);

        fighterMoveDamageLabel = new QLabel(fighterMoveEditorPane);
        fighterMoveDamageLabel->setObjectName("fighterMoveDamageLabel");

        fighterMoveForm->setWidget(3, QFormLayout::ItemRole::LabelRole, fighterMoveDamageLabel);

        fighterMoveDamage = new QHBoxLayout();
        fighterMoveDamage->setObjectName("fighterMoveDamage");
        fighterDamageSpinBox = new QSpinBox(fighterMoveEditorPane);
        fighterDamageSpinBox->setObjectName("fighterDamageSpinBox");
        fighterDamageSpinBox->setMaximum(100000);

        fighterMoveDamage->addWidget(fighterDamageSpinBox);

        fighterStunSpinBox = new QSpinBox(fighterMoveEditorPane);
        fighterStunSpinBox->setObjectName("fighterStunSpinBox");
        fighterStunSpinBox->setMaximum(100000);

        fighterMoveDamage->addWidget(fighterStunSpinBox);


        fighterMoveForm->setLayout(3, QFormLayout::ItemRole::FieldRole, fighterMoveDamage);

        fighterMoveAnimationLabel = new QLabel(fighterMoveEditorPane);
        fighterMoveAnimationLabel->setObjectName("fighterMoveAnimationLabel");

        fighterMoveForm->setWidget(4, QFormLayout::ItemRole::LabelRole, fighterMoveAnimationLabel);

        fighterMoveAnimationEdit = new QLineEdit(fighterMoveEditorPane);
        fighterMoveAnimationEdit->setObjectName("fighterMoveAnimationEdit");

        fighterMoveForm->setWidget(4, QFormLayout::ItemRole::FieldRole, fighterMoveAnimationEdit);

        fighterMoveCancelLabel = new QLabel(fighterMoveEditorPane);
        fighterMoveCancelLabel->setObjectName("fighterMoveCancelLabel");

        fighterMoveForm->setWidget(5, QFormLayout::ItemRole::LabelRole, fighterMoveCancelLabel);

        fighterMoveCancelEdit = new QLineEdit(fighterMoveEditorPane);
        fighterMoveCancelEdit->setObjectName("fighterMoveCancelEdit");

        fighterMoveForm->setWidget(5, QFormLayout::ItemRole::FieldRole, fighterMoveCancelEdit);

        fighterMoveLinksLabel = new QLabel(fighterMoveEditorPane);
        fighterMoveLinksLabel->setObjectName("fighterMoveLinksLabel");

        fighterMoveForm->setWidget(6, QFormLayout::ItemRole::LabelRole, fighterMoveLinksLabel);

        fighterMoveLinks = new QGridLayout();
        fighterMoveLinks->setObjectName("fighterMoveLinks");
        fighterStartSoundEdit = new QLineEdit(fighterMoveEditorPane);
        fighterStartSoundEdit->setObjectName("fighterStartSoundEdit");

        fighterMoveLinks->addWidget(fighterStartSoundEdit, 0, 0, 1, 1);

        fighterHitSoundEdit = new QLineEdit(fighterMoveEditorPane);
        fighterHitSoundEdit->setObjectName("fighterHitSoundEdit");

        fighterMoveLinks->addWidget(fighterHitSoundEdit, 0, 1, 1, 1);

        fighterStartEffectEdit = new QLineEdit(fighterMoveEditorPane);
        fighterStartEffectEdit->setObjectName("fighterStartEffectEdit");

        fighterMoveLinks->addWidget(fighterStartEffectEdit, 1, 0, 1, 1);

        fighterHitEffectEdit = new QLineEdit(fighterMoveEditorPane);
        fighterHitEffectEdit->setObjectName("fighterHitEffectEdit");

        fighterMoveLinks->addWidget(fighterHitEffectEdit, 1, 1, 1, 1);


        fighterMoveForm->setLayout(6, QFormLayout::ItemRole::FieldRole, fighterMoveLinks);

        fighterCanCancelLabel = new QLabel(fighterMoveEditorPane);
        fighterCanCancelLabel->setObjectName("fighterCanCancelLabel");

        fighterMoveForm->setWidget(7, QFormLayout::ItemRole::LabelRole, fighterCanCancelLabel);

        fighterCanCancelCheckBox = new QCheckBox(fighterMoveEditorPane);
        fighterCanCancelCheckBox->setObjectName("fighterCanCancelCheckBox");

        fighterMoveForm->setWidget(7, QFormLayout::ItemRole::FieldRole, fighterCanCancelCheckBox);


        fighterMoveEditorLayout->addLayout(fighterMoveForm);

        fighterColliderTabs = new QTabWidget(fighterMoveEditorPane);
        fighterColliderTabs->setObjectName("fighterColliderTabs");
        fighterHitboxTab = new QWidget();
        fighterHitboxTab->setObjectName("fighterHitboxTab");
        fighterHitboxLayout = new QVBoxLayout(fighterHitboxTab);
        fighterHitboxLayout->setObjectName("fighterHitboxLayout");
        fighterHitboxTable = new QTableWidget(fighterHitboxTab);
        fighterHitboxTable->setObjectName("fighterHitboxTable");

        fighterHitboxLayout->addWidget(fighterHitboxTable);

        fighterHitboxActions = new QHBoxLayout();
        fighterHitboxActions->setObjectName("fighterHitboxActions");
        addFighterHitboxButton = new QPushButton(fighterHitboxTab);
        addFighterHitboxButton->setObjectName("addFighterHitboxButton");

        fighterHitboxActions->addWidget(addFighterHitboxButton);

        removeFighterHitboxButton = new QPushButton(fighterHitboxTab);
        removeFighterHitboxButton->setObjectName("removeFighterHitboxButton");

        fighterHitboxActions->addWidget(removeFighterHitboxButton);


        fighterHitboxLayout->addLayout(fighterHitboxActions);

        fighterColliderTabs->addTab(fighterHitboxTab, QString());
        fighterHurtboxTab = new QWidget();
        fighterHurtboxTab->setObjectName("fighterHurtboxTab");
        fighterHurtboxLayout = new QVBoxLayout(fighterHurtboxTab);
        fighterHurtboxLayout->setObjectName("fighterHurtboxLayout");
        fighterHurtboxTable = new QTableWidget(fighterHurtboxTab);
        fighterHurtboxTable->setObjectName("fighterHurtboxTable");

        fighterHurtboxLayout->addWidget(fighterHurtboxTable);

        fighterHurtboxActions = new QHBoxLayout();
        fighterHurtboxActions->setObjectName("fighterHurtboxActions");
        addFighterHurtboxButton = new QPushButton(fighterHurtboxTab);
        addFighterHurtboxButton->setObjectName("addFighterHurtboxButton");

        fighterHurtboxActions->addWidget(addFighterHurtboxButton);

        removeFighterHurtboxButton = new QPushButton(fighterHurtboxTab);
        removeFighterHurtboxButton->setObjectName("removeFighterHurtboxButton");

        fighterHurtboxActions->addWidget(removeFighterHurtboxButton);


        fighterHurtboxLayout->addLayout(fighterHurtboxActions);

        fighterColliderTabs->addTab(fighterHurtboxTab, QString());
        fighterPushboxTab = new QWidget();
        fighterPushboxTab->setObjectName("fighterPushboxTab");
        fighterPushboxLayout = new QVBoxLayout(fighterPushboxTab);
        fighterPushboxLayout->setObjectName("fighterPushboxLayout");
        fighterPushboxTable = new QTableWidget(fighterPushboxTab);
        fighterPushboxTable->setObjectName("fighterPushboxTable");

        fighterPushboxLayout->addWidget(fighterPushboxTable);

        fighterPushboxActions = new QHBoxLayout();
        fighterPushboxActions->setObjectName("fighterPushboxActions");
        addFighterPushboxButton = new QPushButton(fighterPushboxTab);
        addFighterPushboxButton->setObjectName("addFighterPushboxButton");

        fighterPushboxActions->addWidget(addFighterPushboxButton);

        removeFighterPushboxButton = new QPushButton(fighterPushboxTab);
        removeFighterPushboxButton->setObjectName("removeFighterPushboxButton");

        fighterPushboxActions->addWidget(removeFighterPushboxButton);


        fighterPushboxLayout->addLayout(fighterPushboxActions);

        fighterColliderTabs->addTab(fighterPushboxTab, QString());

        fighterMoveEditorLayout->addWidget(fighterColliderTabs);

        fighterPreviewNoteLabel = new QLabel(fighterMoveEditorPane);
        fighterPreviewNoteLabel->setObjectName("fighterPreviewNoteLabel");
        fighterPreviewNoteLabel->setWordWrap(true);

        fighterMoveEditorLayout->addWidget(fighterPreviewNoteLabel);

        fighterMoveSplitter->addWidget(fighterMoveEditorPane);

        fighterMovesLayout->addWidget(fighterMoveSplitter);

        fighterWorkspaceTabs->addTab(fighterMovesTab, QString());
        fighterPreviewTab = new QWidget();
        fighterPreviewTab->setObjectName("fighterPreviewTab");
        fighterPreviewLayout = new QVBoxLayout(fighterPreviewTab);
        fighterPreviewLayout->setObjectName("fighterPreviewLayout");
        fighterPreviewHost = new QWidget(fighterPreviewTab);
        fighterPreviewHost->setObjectName("fighterPreviewHost");

        fighterPreviewLayout->addWidget(fighterPreviewHost);

        fighterTimelineLayout = new QHBoxLayout();
        fighterTimelineLayout->setObjectName("fighterTimelineLayout");
        fighterFrameLabel = new QLabel(fighterPreviewTab);
        fighterFrameLabel->setObjectName("fighterFrameLabel");

        fighterTimelineLayout->addWidget(fighterFrameLabel);

        fighterFrameSlider = new QSlider(fighterPreviewTab);
        fighterFrameSlider->setObjectName("fighterFrameSlider");
        fighterFrameSlider->setOrientation(Qt::Horizontal);
        fighterFrameSlider->setMaximum(30);

        fighterTimelineLayout->addWidget(fighterFrameSlider);

        fighterFrameStatusLabel = new QLabel(fighterPreviewTab);
        fighterFrameStatusLabel->setObjectName("fighterFrameStatusLabel");

        fighterTimelineLayout->addWidget(fighterFrameStatusLabel);


        fighterPreviewLayout->addLayout(fighterTimelineLayout);

        fighterPreviewStatusLabel = new QLabel(fighterPreviewTab);
        fighterPreviewStatusLabel->setObjectName("fighterPreviewStatusLabel");

        fighterPreviewLayout->addWidget(fighterPreviewStatusLabel);

        fighterWorkspaceTabs->addTab(fighterPreviewTab, QString());
        fighterAdvancedJsonTab = new QWidget();
        fighterAdvancedJsonTab->setObjectName("fighterAdvancedJsonTab");
        fighterAdvancedJsonLayout = new QVBoxLayout(fighterAdvancedJsonTab);
        fighterAdvancedJsonLayout->setObjectName("fighterAdvancedJsonLayout");
        fighterAdvancedJsonHelp = new QLabel(fighterAdvancedJsonTab);
        fighterAdvancedJsonHelp->setObjectName("fighterAdvancedJsonHelp");
        fighterAdvancedJsonHelp->setWordWrap(true);

        fighterAdvancedJsonLayout->addWidget(fighterAdvancedJsonHelp);

        fighterAdvancedJsonEdit = new QPlainTextEdit(fighterAdvancedJsonTab);
        fighterAdvancedJsonEdit->setObjectName("fighterAdvancedJsonEdit");

        fighterAdvancedJsonLayout->addWidget(fighterAdvancedJsonEdit);

        applyFighterAdvancedJsonButton = new QPushButton(fighterAdvancedJsonTab);
        applyFighterAdvancedJsonButton->setObjectName("applyFighterAdvancedJsonButton");

        fighterAdvancedJsonLayout->addWidget(applyFighterAdvancedJsonButton);

        fighterWorkspaceTabs->addTab(fighterAdvancedJsonTab, QString());

        fighterPageLayout->addWidget(fighterWorkspaceTabs);


        retranslateUi(FightingCharacterPage);

        QMetaObject::connectSlotsByName(FightingCharacterPage);
    } // setupUi

    void retranslateUi(QWidget *FightingCharacterPage)
    {
        newFighterButton->setText(QCoreApplication::translate("FightingCharacterPage", "New character", nullptr));
        openFighterButton->setText(QCoreApplication::translate("FightingCharacterPage", "Open JSON\342\200\246", nullptr));
        saveFighterButton->setText(QCoreApplication::translate("FightingCharacterPage", "Save", nullptr));
        saveAsFighterButton->setText(QCoreApplication::translate("FightingCharacterPage", "Save as\342\200\246", nullptr));
        fighterDocumentStatusLabel->setText(QCoreApplication::translate("FightingCharacterPage", "New character", nullptr));
        fighterIdLabel->setText(QCoreApplication::translate("FightingCharacterPage", "ID", nullptr));
        fighterNameLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Internal name", nullptr));
        fighterDisplayNameLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Display name", nullptr));
        fighterAuthorLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Author", nullptr));
        fighterSpriteSheetLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Sprite sheet", nullptr));
        fighterDescriptionLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Description", nullptr));
        fighterStatsGroup->setTitle(QCoreApplication::translate("FightingCharacterPage", "Engine stats", nullptr));
        fighterHealthLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Health", nullptr));
        fighterWalkSpeedLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Walk speed", nullptr));
        fighterJumpSpeedLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Jump speed", nullptr));
        fighterGravityLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Gravity", nullptr));
        fighterWorkspaceTabs->setTabText(fighterWorkspaceTabs->indexOf(fighterIdentityTab), QCoreApplication::translate("FightingCharacterPage", "Character", nullptr));
        fighterMoveListTitle->setText(QCoreApplication::translate("FightingCharacterPage", "Moves", nullptr));
        addFighterMoveButton->setText(QCoreApplication::translate("FightingCharacterPage", "Add", nullptr));
        removeFighterMoveButton->setText(QCoreApplication::translate("FightingCharacterPage", "Remove", nullptr));
        fighterMoveNameLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Move name", nullptr));
        fighterMoveCategoryLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Category", nullptr));
        fighterMoveFramesLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Total / startup / active / recovery", nullptr));
        fighterMoveDamageLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Damage / stun", nullptr));
        fighterMoveAnimationLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Animation", nullptr));
        fighterMoveCancelLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Cancel into", nullptr));
        fighterMoveLinksLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Startup / hit SFX and VFX", nullptr));
        fighterStartSoundEdit->setPlaceholderText(QCoreApplication::translate("FightingCharacterPage", "Startup sound", nullptr));
        fighterHitSoundEdit->setPlaceholderText(QCoreApplication::translate("FightingCharacterPage", "Hit sound", nullptr));
        fighterStartEffectEdit->setPlaceholderText(QCoreApplication::translate("FightingCharacterPage", "Startup effect", nullptr));
        fighterHitEffectEdit->setPlaceholderText(QCoreApplication::translate("FightingCharacterPage", "Hit effect", nullptr));
        fighterCanCancelLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Cancel", nullptr));
        fighterCanCancelCheckBox->setText(QCoreApplication::translate("FightingCharacterPage", "Can cancel", nullptr));
        addFighterHitboxButton->setText(QCoreApplication::translate("FightingCharacterPage", "Add hitbox", nullptr));
        removeFighterHitboxButton->setText(QCoreApplication::translate("FightingCharacterPage", "Remove", nullptr));
        fighterColliderTabs->setTabText(fighterColliderTabs->indexOf(fighterHitboxTab), QCoreApplication::translate("FightingCharacterPage", "Hitboxes", nullptr));
        addFighterHurtboxButton->setText(QCoreApplication::translate("FightingCharacterPage", "Add hurtbox", nullptr));
        removeFighterHurtboxButton->setText(QCoreApplication::translate("FightingCharacterPage", "Remove", nullptr));
        fighterColliderTabs->setTabText(fighterColliderTabs->indexOf(fighterHurtboxTab), QCoreApplication::translate("FightingCharacterPage", "Hurtboxes", nullptr));
        addFighterPushboxButton->setText(QCoreApplication::translate("FightingCharacterPage", "Add pushbox", nullptr));
        removeFighterPushboxButton->setText(QCoreApplication::translate("FightingCharacterPage", "Remove", nullptr));
        fighterColliderTabs->setTabText(fighterColliderTabs->indexOf(fighterPushboxTab), QCoreApplication::translate("FightingCharacterPage", "Pushboxes", nullptr));
        fighterPreviewNoteLabel->setText(QCoreApplication::translate("FightingCharacterPage", "CharacterData JSON is saved in the WinEngine format. Live combat simulation is not part of this editor yet.", nullptr));
        fighterWorkspaceTabs->setTabText(fighterWorkspaceTabs->indexOf(fighterMovesTab), QCoreApplication::translate("FightingCharacterPage", "Moves and collision", nullptr));
        fighterFrameLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Move frame", nullptr));
        fighterFrameStatusLabel->setText(QCoreApplication::translate("FightingCharacterPage", "0 / 30", nullptr));
        fighterPreviewStatusLabel->setText(QCoreApplication::translate("FightingCharacterPage", "Select a move and edit its local-space boxes.", nullptr));
        fighterWorkspaceTabs->setTabText(fighterWorkspaceTabs->indexOf(fighterPreviewTab), QCoreApplication::translate("FightingCharacterPage", "Collider preview", nullptr));
        fighterAdvancedJsonHelp->setText(QCoreApplication::translate("FightingCharacterPage", "Access the complete CharacterData model, including state animations, input motions, AI settings and custom data. JSON is validated by the engine model before replacing the document.", nullptr));
        fighterAdvancedJsonEdit->setPlaceholderText(QCoreApplication::translate("FightingCharacterPage", "Complete engine CharacterData JSON", nullptr));
        applyFighterAdvancedJsonButton->setText(QCoreApplication::translate("FightingCharacterPage", "Validate and apply full CharacterData", nullptr));
        fighterWorkspaceTabs->setTabText(fighterWorkspaceTabs->indexOf(fighterAdvancedJsonTab), QCoreApplication::translate("FightingCharacterPage", "Advanced engine data", nullptr));
        (void)FightingCharacterPage;
    } // retranslateUi

};

namespace Ui {
    class FightingCharacterPage: public Ui_FightingCharacterPage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_FIGHTINGCHARACTERPAGE_H
