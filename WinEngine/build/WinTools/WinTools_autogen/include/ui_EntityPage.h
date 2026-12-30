/********************************************************************************
** Form generated from reading UI file 'EntityPage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_ENTITYPAGE_H
#define UI_ENTITYPAGE_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_EntityPage
{
public:
    QVBoxLayout *entityLayout;
    QHBoxLayout *entityToolbar;
    QPushButton *newEntityButton;
    QPushButton *openEntityButton;
    QPushButton *saveEntityButton;
    QPushButton *saveAsEntityButton;
    QLabel *entityFileLabel;
    QSplitter *entitySplitter;
    QWidget *entityViewportHost;
    QWidget *entityInspectorPanel;
    QVBoxLayout *entityInspectorLayout;
    QLabel *entityTitle;
    QFormLayout *entityProfileLayout;
    QLabel *entityProfileNameLabel;
    QLineEdit *entityProfileNameEdit;
    QLabel *collidersTitle;
    QListWidget *colliderList;
    QHBoxLayout *colliderButtonsLayout;
    QPushButton *addBoxColliderButton;
    QPushButton *addCircleColliderButton;
    QPushButton *addCapsuleColliderButton;
    QPushButton *removeColliderButton;
    QGroupBox *colliderPropertiesGroup;
    QFormLayout *colliderPropertiesLayout;
    QLabel *colliderShapeLabel;
    QLabel *colliderShapeValue;
    QLabel *colliderNameLabel;
    QLineEdit *colliderNameEdit;
    QLabel *colliderSemanticLabel;
    QLineEdit *colliderSemanticEdit;
    QLabel *colliderOffsetXLabel;
    QHBoxLayout *colliderOffsetLayout;
    QDoubleSpinBox *colliderOffsetXSpinBox;
    QDoubleSpinBox *colliderOffsetYSpinBox;
    QLabel *colliderRotationLabel;
    QDoubleSpinBox *colliderRotationSpinBox;
    QLabel *colliderWidthLabel;
    QHBoxLayout *colliderSizeLayout;
    QDoubleSpinBox *colliderWidthSpinBox;
    QDoubleSpinBox *colliderHeightSpinBox;
    QLabel *colliderRadiusLabel;
    QDoubleSpinBox *colliderRadiusSpinBox;
    QLabel *colliderTriggerLabel;
    QCheckBox *colliderTriggerCheckBox;
    QLabel *colliderVerticesLabel;
    QWidget *colliderVerticesHost;
    QVBoxLayout *colliderVerticesLayout;
    QTableWidget *colliderVerticesTable;
    QHBoxLayout *colliderVertexButtonsLayout;
    QPushButton *addColliderVertexButton;
    QPushButton *removeColliderVertexButton;
    QHBoxLayout *advancedColliderButtonsLayout;
    QComboBox *advancedColliderShapeComboBox;
    QPushButton *addAdvancedColliderButton;
    QTabWidget *entityAdvancedTabs;
    QWidget *entityTemplateTab;
    QVBoxLayout *entityTemplateLayout;
    QComboBox *entityArchetypeComboBox;
    QPushButton *applyEntityArchetypeButton;
    QWidget *entityLinksTab;
    QFormLayout *entityLinksLayout;
    QLabel *entityAnimationProjectLabel;
    QLineEdit *entityAnimationProjectEdit;
    QLabel *entityDefaultClipLabel;
    QLineEdit *entityDefaultClipEdit;
    QLabel *entityFightingCharacterLabel;
    QLineEdit *entityFightingCharacterEdit;
    QWidget *entityPropertiesTab;
    QVBoxLayout *entityPropertiesLayout;
    QTableWidget *entityCustomPropertiesTable;
    QHBoxLayout *entityPropertiesActionsLayout;
    QPushButton *addEntityPropertyButton;
    QPushButton *removeEntityPropertyButton;
    QWidget *entitySoundsTab;
    QVBoxLayout *entitySoundsLayout;
    QTableWidget *entitySoundsTable;
    QHBoxLayout *entitySoundsActionsLayout;
    QPushButton *addEntitySoundButton;
    QPushButton *removeEntitySoundButton;
    QWidget *entityEffectsTab;
    QVBoxLayout *entityEffectsLayout;
    QTableWidget *entityEffectsTable;
    QHBoxLayout *entityEffectsActionsLayout;
    QPushButton *addEntityEffectButton;
    QPushButton *removeEntityEffectButton;
    QLabel *entityStatusLabel;

    void setupUi(QWidget *EntityPage)
    {
        if (EntityPage->objectName().isEmpty())
            EntityPage->setObjectName("EntityPage");
        entityLayout = new QVBoxLayout(EntityPage);
        entityLayout->setObjectName("entityLayout");
        entityToolbar = new QHBoxLayout();
        entityToolbar->setObjectName("entityToolbar");
        newEntityButton = new QPushButton(EntityPage);
        newEntityButton->setObjectName("newEntityButton");

        entityToolbar->addWidget(newEntityButton);

        openEntityButton = new QPushButton(EntityPage);
        openEntityButton->setObjectName("openEntityButton");

        entityToolbar->addWidget(openEntityButton);

        saveEntityButton = new QPushButton(EntityPage);
        saveEntityButton->setObjectName("saveEntityButton");

        entityToolbar->addWidget(saveEntityButton);

        saveAsEntityButton = new QPushButton(EntityPage);
        saveAsEntityButton->setObjectName("saveAsEntityButton");

        entityToolbar->addWidget(saveAsEntityButton);


        entityLayout->addLayout(entityToolbar);

        entityFileLabel = new QLabel(EntityPage);
        entityFileLabel->setObjectName("entityFileLabel");
        entityFileLabel->setWordWrap(true);

        entityLayout->addWidget(entityFileLabel);

        entitySplitter = new QSplitter(EntityPage);
        entitySplitter->setObjectName("entitySplitter");
        entitySplitter->setOrientation(Qt::Horizontal);
        entityViewportHost = new QWidget(entitySplitter);
        entityViewportHost->setObjectName("entityViewportHost");
        entitySplitter->addWidget(entityViewportHost);
        entityInspectorPanel = new QWidget(entitySplitter);
        entityInspectorPanel->setObjectName("entityInspectorPanel");
        entityInspectorPanel->setMinimumSize(QSize(300, 0));
        entityInspectorPanel->setMaximumSize(QSize(390, 16777215));
        entityInspectorLayout = new QVBoxLayout(entityInspectorPanel);
        entityInspectorLayout->setObjectName("entityInspectorLayout");
        entityInspectorLayout->setContentsMargins(0, 0, 0, 0);
        entityTitle = new QLabel(entityInspectorPanel);
        entityTitle->setObjectName("entityTitle");
        entityTitle->setStyleSheet(QString::fromUtf8("font-size: 18px; font-weight: 700;"));

        entityInspectorLayout->addWidget(entityTitle);

        entityProfileLayout = new QFormLayout();
        entityProfileLayout->setObjectName("entityProfileLayout");
        entityProfileNameLabel = new QLabel(entityInspectorPanel);
        entityProfileNameLabel->setObjectName("entityProfileNameLabel");

        entityProfileLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, entityProfileNameLabel);

        entityProfileNameEdit = new QLineEdit(entityInspectorPanel);
        entityProfileNameEdit->setObjectName("entityProfileNameEdit");

        entityProfileLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, entityProfileNameEdit);


        entityInspectorLayout->addLayout(entityProfileLayout);

        collidersTitle = new QLabel(entityInspectorPanel);
        collidersTitle->setObjectName("collidersTitle");

        entityInspectorLayout->addWidget(collidersTitle);

        colliderList = new QListWidget(entityInspectorPanel);
        colliderList->setObjectName("colliderList");

        entityInspectorLayout->addWidget(colliderList);

        colliderButtonsLayout = new QHBoxLayout();
        colliderButtonsLayout->setObjectName("colliderButtonsLayout");
        addBoxColliderButton = new QPushButton(entityInspectorPanel);
        addBoxColliderButton->setObjectName("addBoxColliderButton");

        colliderButtonsLayout->addWidget(addBoxColliderButton);

        addCircleColliderButton = new QPushButton(entityInspectorPanel);
        addCircleColliderButton->setObjectName("addCircleColliderButton");

        colliderButtonsLayout->addWidget(addCircleColliderButton);

        addCapsuleColliderButton = new QPushButton(entityInspectorPanel);
        addCapsuleColliderButton->setObjectName("addCapsuleColliderButton");

        colliderButtonsLayout->addWidget(addCapsuleColliderButton);

        removeColliderButton = new QPushButton(entityInspectorPanel);
        removeColliderButton->setObjectName("removeColliderButton");

        colliderButtonsLayout->addWidget(removeColliderButton);


        entityInspectorLayout->addLayout(colliderButtonsLayout);

        colliderPropertiesGroup = new QGroupBox(entityInspectorPanel);
        colliderPropertiesGroup->setObjectName("colliderPropertiesGroup");
        colliderPropertiesLayout = new QFormLayout(colliderPropertiesGroup);
        colliderPropertiesLayout->setObjectName("colliderPropertiesLayout");
        colliderShapeLabel = new QLabel(colliderPropertiesGroup);
        colliderShapeLabel->setObjectName("colliderShapeLabel");

        colliderPropertiesLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, colliderShapeLabel);

        colliderShapeValue = new QLabel(colliderPropertiesGroup);
        colliderShapeValue->setObjectName("colliderShapeValue");

        colliderPropertiesLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, colliderShapeValue);

        colliderNameLabel = new QLabel(colliderPropertiesGroup);
        colliderNameLabel->setObjectName("colliderNameLabel");

        colliderPropertiesLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, colliderNameLabel);

        colliderNameEdit = new QLineEdit(colliderPropertiesGroup);
        colliderNameEdit->setObjectName("colliderNameEdit");

        colliderPropertiesLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, colliderNameEdit);

        colliderSemanticLabel = new QLabel(colliderPropertiesGroup);
        colliderSemanticLabel->setObjectName("colliderSemanticLabel");

        colliderPropertiesLayout->setWidget(2, QFormLayout::ItemRole::LabelRole, colliderSemanticLabel);

        colliderSemanticEdit = new QLineEdit(colliderPropertiesGroup);
        colliderSemanticEdit->setObjectName("colliderSemanticEdit");

        colliderPropertiesLayout->setWidget(2, QFormLayout::ItemRole::FieldRole, colliderSemanticEdit);

        colliderOffsetXLabel = new QLabel(colliderPropertiesGroup);
        colliderOffsetXLabel->setObjectName("colliderOffsetXLabel");

        colliderPropertiesLayout->setWidget(3, QFormLayout::ItemRole::LabelRole, colliderOffsetXLabel);

        colliderOffsetLayout = new QHBoxLayout();
        colliderOffsetLayout->setObjectName("colliderOffsetLayout");
        colliderOffsetXSpinBox = new QDoubleSpinBox(colliderPropertiesGroup);
        colliderOffsetXSpinBox->setObjectName("colliderOffsetXSpinBox");
        colliderOffsetXSpinBox->setMinimum(-100000.000000000000000);
        colliderOffsetXSpinBox->setMaximum(100000.000000000000000);

        colliderOffsetLayout->addWidget(colliderOffsetXSpinBox);

        colliderOffsetYSpinBox = new QDoubleSpinBox(colliderPropertiesGroup);
        colliderOffsetYSpinBox->setObjectName("colliderOffsetYSpinBox");
        colliderOffsetYSpinBox->setMinimum(-100000.000000000000000);
        colliderOffsetYSpinBox->setMaximum(100000.000000000000000);

        colliderOffsetLayout->addWidget(colliderOffsetYSpinBox);


        colliderPropertiesLayout->setLayout(3, QFormLayout::ItemRole::FieldRole, colliderOffsetLayout);

        colliderRotationLabel = new QLabel(colliderPropertiesGroup);
        colliderRotationLabel->setObjectName("colliderRotationLabel");

        colliderPropertiesLayout->setWidget(4, QFormLayout::ItemRole::LabelRole, colliderRotationLabel);

        colliderRotationSpinBox = new QDoubleSpinBox(colliderPropertiesGroup);
        colliderRotationSpinBox->setObjectName("colliderRotationSpinBox");
        colliderRotationSpinBox->setMinimum(-360.000000000000000);
        colliderRotationSpinBox->setMaximum(360.000000000000000);

        colliderPropertiesLayout->setWidget(4, QFormLayout::ItemRole::FieldRole, colliderRotationSpinBox);

        colliderWidthLabel = new QLabel(colliderPropertiesGroup);
        colliderWidthLabel->setObjectName("colliderWidthLabel");

        colliderPropertiesLayout->setWidget(5, QFormLayout::ItemRole::LabelRole, colliderWidthLabel);

        colliderSizeLayout = new QHBoxLayout();
        colliderSizeLayout->setObjectName("colliderSizeLayout");
        colliderWidthSpinBox = new QDoubleSpinBox(colliderPropertiesGroup);
        colliderWidthSpinBox->setObjectName("colliderWidthSpinBox");
        colliderWidthSpinBox->setMinimum(0.100000000000000);
        colliderWidthSpinBox->setMaximum(100000.000000000000000);

        colliderSizeLayout->addWidget(colliderWidthSpinBox);

        colliderHeightSpinBox = new QDoubleSpinBox(colliderPropertiesGroup);
        colliderHeightSpinBox->setObjectName("colliderHeightSpinBox");
        colliderHeightSpinBox->setMinimum(0.100000000000000);
        colliderHeightSpinBox->setMaximum(100000.000000000000000);

        colliderSizeLayout->addWidget(colliderHeightSpinBox);


        colliderPropertiesLayout->setLayout(5, QFormLayout::ItemRole::FieldRole, colliderSizeLayout);

        colliderRadiusLabel = new QLabel(colliderPropertiesGroup);
        colliderRadiusLabel->setObjectName("colliderRadiusLabel");

        colliderPropertiesLayout->setWidget(6, QFormLayout::ItemRole::LabelRole, colliderRadiusLabel);

        colliderRadiusSpinBox = new QDoubleSpinBox(colliderPropertiesGroup);
        colliderRadiusSpinBox->setObjectName("colliderRadiusSpinBox");
        colliderRadiusSpinBox->setMinimum(0.100000000000000);
        colliderRadiusSpinBox->setMaximum(100000.000000000000000);

        colliderPropertiesLayout->setWidget(6, QFormLayout::ItemRole::FieldRole, colliderRadiusSpinBox);

        colliderTriggerLabel = new QLabel(colliderPropertiesGroup);
        colliderTriggerLabel->setObjectName("colliderTriggerLabel");

        colliderPropertiesLayout->setWidget(7, QFormLayout::ItemRole::LabelRole, colliderTriggerLabel);

        colliderTriggerCheckBox = new QCheckBox(colliderPropertiesGroup);
        colliderTriggerCheckBox->setObjectName("colliderTriggerCheckBox");

        colliderPropertiesLayout->setWidget(7, QFormLayout::ItemRole::FieldRole, colliderTriggerCheckBox);

        colliderVerticesLabel = new QLabel(colliderPropertiesGroup);
        colliderVerticesLabel->setObjectName("colliderVerticesLabel");

        colliderPropertiesLayout->setWidget(8, QFormLayout::ItemRole::LabelRole, colliderVerticesLabel);

        colliderVerticesHost = new QWidget(colliderPropertiesGroup);
        colliderVerticesHost->setObjectName("colliderVerticesHost");
        colliderVerticesLayout = new QVBoxLayout(colliderVerticesHost);
        colliderVerticesLayout->setObjectName("colliderVerticesLayout");
        colliderVerticesTable = new QTableWidget(colliderVerticesHost);
        colliderVerticesTable->setObjectName("colliderVerticesTable");

        colliderVerticesLayout->addWidget(colliderVerticesTable);

        colliderVertexButtonsLayout = new QHBoxLayout();
        colliderVertexButtonsLayout->setObjectName("colliderVertexButtonsLayout");
        addColliderVertexButton = new QPushButton(colliderVerticesHost);
        addColliderVertexButton->setObjectName("addColliderVertexButton");

        colliderVertexButtonsLayout->addWidget(addColliderVertexButton);

        removeColliderVertexButton = new QPushButton(colliderVerticesHost);
        removeColliderVertexButton->setObjectName("removeColliderVertexButton");

        colliderVertexButtonsLayout->addWidget(removeColliderVertexButton);


        colliderVerticesLayout->addLayout(colliderVertexButtonsLayout);


        colliderPropertiesLayout->setWidget(8, QFormLayout::ItemRole::FieldRole, colliderVerticesHost);


        entityInspectorLayout->addWidget(colliderPropertiesGroup);

        advancedColliderButtonsLayout = new QHBoxLayout();
        advancedColliderButtonsLayout->setObjectName("advancedColliderButtonsLayout");
        advancedColliderShapeComboBox = new QComboBox(entityInspectorPanel);
        advancedColliderShapeComboBox->addItem(QString());
        advancedColliderShapeComboBox->addItem(QString());
        advancedColliderShapeComboBox->addItem(QString());
        advancedColliderShapeComboBox->setObjectName("advancedColliderShapeComboBox");

        advancedColliderButtonsLayout->addWidget(advancedColliderShapeComboBox);

        addAdvancedColliderButton = new QPushButton(entityInspectorPanel);
        addAdvancedColliderButton->setObjectName("addAdvancedColliderButton");

        advancedColliderButtonsLayout->addWidget(addAdvancedColliderButton);


        entityInspectorLayout->addLayout(advancedColliderButtonsLayout);

        entityAdvancedTabs = new QTabWidget(entityInspectorPanel);
        entityAdvancedTabs->setObjectName("entityAdvancedTabs");
        entityTemplateTab = new QWidget();
        entityTemplateTab->setObjectName("entityTemplateTab");
        entityTemplateLayout = new QVBoxLayout(entityTemplateTab);
        entityTemplateLayout->setObjectName("entityTemplateLayout");
        entityArchetypeComboBox = new QComboBox(entityTemplateTab);
        entityArchetypeComboBox->addItem(QString());
        entityArchetypeComboBox->addItem(QString());
        entityArchetypeComboBox->addItem(QString());
        entityArchetypeComboBox->addItem(QString());
        entityArchetypeComboBox->addItem(QString());
        entityArchetypeComboBox->addItem(QString());
        entityArchetypeComboBox->setObjectName("entityArchetypeComboBox");

        entityTemplateLayout->addWidget(entityArchetypeComboBox);

        applyEntityArchetypeButton = new QPushButton(entityTemplateTab);
        applyEntityArchetypeButton->setObjectName("applyEntityArchetypeButton");

        entityTemplateLayout->addWidget(applyEntityArchetypeButton);

        entityAdvancedTabs->addTab(entityTemplateTab, QString());
        entityLinksTab = new QWidget();
        entityLinksTab->setObjectName("entityLinksTab");
        entityLinksLayout = new QFormLayout(entityLinksTab);
        entityLinksLayout->setObjectName("entityLinksLayout");
        entityAnimationProjectLabel = new QLabel(entityLinksTab);
        entityAnimationProjectLabel->setObjectName("entityAnimationProjectLabel");

        entityLinksLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, entityAnimationProjectLabel);

        entityAnimationProjectEdit = new QLineEdit(entityLinksTab);
        entityAnimationProjectEdit->setObjectName("entityAnimationProjectEdit");

        entityLinksLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, entityAnimationProjectEdit);

        entityDefaultClipLabel = new QLabel(entityLinksTab);
        entityDefaultClipLabel->setObjectName("entityDefaultClipLabel");

        entityLinksLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, entityDefaultClipLabel);

        entityDefaultClipEdit = new QLineEdit(entityLinksTab);
        entityDefaultClipEdit->setObjectName("entityDefaultClipEdit");

        entityLinksLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, entityDefaultClipEdit);

        entityFightingCharacterLabel = new QLabel(entityLinksTab);
        entityFightingCharacterLabel->setObjectName("entityFightingCharacterLabel");

        entityLinksLayout->setWidget(2, QFormLayout::ItemRole::LabelRole, entityFightingCharacterLabel);

        entityFightingCharacterEdit = new QLineEdit(entityLinksTab);
        entityFightingCharacterEdit->setObjectName("entityFightingCharacterEdit");

        entityLinksLayout->setWidget(2, QFormLayout::ItemRole::FieldRole, entityFightingCharacterEdit);

        entityAdvancedTabs->addTab(entityLinksTab, QString());
        entityPropertiesTab = new QWidget();
        entityPropertiesTab->setObjectName("entityPropertiesTab");
        entityPropertiesLayout = new QVBoxLayout(entityPropertiesTab);
        entityPropertiesLayout->setObjectName("entityPropertiesLayout");
        entityCustomPropertiesTable = new QTableWidget(entityPropertiesTab);
        entityCustomPropertiesTable->setObjectName("entityCustomPropertiesTable");

        entityPropertiesLayout->addWidget(entityCustomPropertiesTable);

        entityPropertiesActionsLayout = new QHBoxLayout();
        entityPropertiesActionsLayout->setObjectName("entityPropertiesActionsLayout");
        addEntityPropertyButton = new QPushButton(entityPropertiesTab);
        addEntityPropertyButton->setObjectName("addEntityPropertyButton");

        entityPropertiesActionsLayout->addWidget(addEntityPropertyButton);

        removeEntityPropertyButton = new QPushButton(entityPropertiesTab);
        removeEntityPropertyButton->setObjectName("removeEntityPropertyButton");

        entityPropertiesActionsLayout->addWidget(removeEntityPropertyButton);


        entityPropertiesLayout->addLayout(entityPropertiesActionsLayout);

        entityAdvancedTabs->addTab(entityPropertiesTab, QString());
        entitySoundsTab = new QWidget();
        entitySoundsTab->setObjectName("entitySoundsTab");
        entitySoundsLayout = new QVBoxLayout(entitySoundsTab);
        entitySoundsLayout->setObjectName("entitySoundsLayout");
        entitySoundsTable = new QTableWidget(entitySoundsTab);
        entitySoundsTable->setObjectName("entitySoundsTable");

        entitySoundsLayout->addWidget(entitySoundsTable);

        entitySoundsActionsLayout = new QHBoxLayout();
        entitySoundsActionsLayout->setObjectName("entitySoundsActionsLayout");
        addEntitySoundButton = new QPushButton(entitySoundsTab);
        addEntitySoundButton->setObjectName("addEntitySoundButton");

        entitySoundsActionsLayout->addWidget(addEntitySoundButton);

        removeEntitySoundButton = new QPushButton(entitySoundsTab);
        removeEntitySoundButton->setObjectName("removeEntitySoundButton");

        entitySoundsActionsLayout->addWidget(removeEntitySoundButton);


        entitySoundsLayout->addLayout(entitySoundsActionsLayout);

        entityAdvancedTabs->addTab(entitySoundsTab, QString());
        entityEffectsTab = new QWidget();
        entityEffectsTab->setObjectName("entityEffectsTab");
        entityEffectsLayout = new QVBoxLayout(entityEffectsTab);
        entityEffectsLayout->setObjectName("entityEffectsLayout");
        entityEffectsTable = new QTableWidget(entityEffectsTab);
        entityEffectsTable->setObjectName("entityEffectsTable");

        entityEffectsLayout->addWidget(entityEffectsTable);

        entityEffectsActionsLayout = new QHBoxLayout();
        entityEffectsActionsLayout->setObjectName("entityEffectsActionsLayout");
        addEntityEffectButton = new QPushButton(entityEffectsTab);
        addEntityEffectButton->setObjectName("addEntityEffectButton");

        entityEffectsActionsLayout->addWidget(addEntityEffectButton);

        removeEntityEffectButton = new QPushButton(entityEffectsTab);
        removeEntityEffectButton->setObjectName("removeEntityEffectButton");

        entityEffectsActionsLayout->addWidget(removeEntityEffectButton);


        entityEffectsLayout->addLayout(entityEffectsActionsLayout);

        entityAdvancedTabs->addTab(entityEffectsTab, QString());

        entityInspectorLayout->addWidget(entityAdvancedTabs);

        entityStatusLabel = new QLabel(entityInspectorPanel);
        entityStatusLabel->setObjectName("entityStatusLabel");
        entityStatusLabel->setWordWrap(true);

        entityInspectorLayout->addWidget(entityStatusLabel);

        entitySplitter->addWidget(entityInspectorPanel);

        entityLayout->addWidget(entitySplitter);


        retranslateUi(EntityPage);

        QMetaObject::connectSlotsByName(EntityPage);
    } // setupUi

    void retranslateUi(QWidget *EntityPage)
    {
        newEntityButton->setText(QCoreApplication::translate("EntityPage", "Nouvelle entit\303\251", nullptr));
        openEntityButton->setText(QCoreApplication::translate("EntityPage", "Ouvrir .wtentity.json\342\200\246", nullptr));
        saveEntityButton->setText(QCoreApplication::translate("EntityPage", "Enregistrer", nullptr));
        saveAsEntityButton->setText(QCoreApplication::translate("EntityPage", "Enregistrer sous\342\200\246", nullptr));
        entityFileLabel->setText(QCoreApplication::translate("EntityPage", "Nouvelle entit\303\251 non enregistr\303\251e", nullptr));
        entityTitle->setText(QCoreApplication::translate("EntityPage", "Profil d\342\200\231entit\303\251 WinEngine", nullptr));
        entityProfileNameLabel->setText(QCoreApplication::translate("EntityPage", "Nom", nullptr));
        collidersTitle->setText(QCoreApplication::translate("EntityPage", "Colliders", nullptr));
        addBoxColliderButton->setText(QCoreApplication::translate("EntityPage", "+ Box", nullptr));
        addCircleColliderButton->setText(QCoreApplication::translate("EntityPage", "+ Cercle", nullptr));
        addCapsuleColliderButton->setText(QCoreApplication::translate("EntityPage", "+ Capsule", nullptr));
        removeColliderButton->setText(QCoreApplication::translate("EntityPage", "Supprimer", nullptr));
        colliderPropertiesGroup->setTitle(QCoreApplication::translate("EntityPage", "Propri\303\251t\303\251s du collider", nullptr));
        colliderShapeLabel->setText(QCoreApplication::translate("EntityPage", "Forme (moteur)", nullptr));
        colliderShapeValue->setText(QCoreApplication::translate("EntityPage", "\342\200\224", nullptr));
        colliderNameLabel->setText(QCoreApplication::translate("EntityPage", "Nom", nullptr));
        colliderSemanticLabel->setText(QCoreApplication::translate("EntityPage", "S\303\251mantique", nullptr));
        colliderOffsetXLabel->setText(QCoreApplication::translate("EntityPage", "D\303\251calage X / Y", nullptr));
        colliderRotationLabel->setText(QCoreApplication::translate("EntityPage", "Rotation (\302\260)", nullptr));
        colliderWidthLabel->setText(QCoreApplication::translate("EntityPage", "Largeur / hauteur", nullptr));
        colliderRadiusLabel->setText(QCoreApplication::translate("EntityPage", "Rayon", nullptr));
        colliderTriggerLabel->setText(QCoreApplication::translate("EntityPage", "Trigger", nullptr));
        colliderTriggerCheckBox->setText(QCoreApplication::translate("EntityPage", "Sans collision solide", nullptr));
        colliderVerticesLabel->setText(QCoreApplication::translate("EntityPage", "Sommets locaux X/Y", nullptr));
        addColliderVertexButton->setText(QCoreApplication::translate("EntityPage", "Ajouter sommet", nullptr));
        removeColliderVertexButton->setText(QCoreApplication::translate("EntityPage", "Retirer sommet", nullptr));
        advancedColliderShapeComboBox->setItemText(0, QCoreApplication::translate("EntityPage", "Polygone", nullptr));
        advancedColliderShapeComboBox->setItemText(1, QCoreApplication::translate("EntityPage", "Ligne", nullptr));
        advancedColliderShapeComboBox->setItemText(2, QCoreApplication::translate("EntityPage", "Point", nullptr));

        addAdvancedColliderButton->setText(QCoreApplication::translate("EntityPage", "Ajouter forme", nullptr));
        entityArchetypeComboBox->setItemText(0, QCoreApplication::translate("EntityPage", "Prop / D\303\251cor", nullptr));
        entityArchetypeComboBox->setItemText(1, QCoreApplication::translate("EntityPage", "PNJ / Dialogue", nullptr));
        entityArchetypeComboBox->setItemText(2, QCoreApplication::translate("EntityPage", "Ennemi plateforme", nullptr));
        entityArchetypeComboBox->setItemText(3, QCoreApplication::translate("EntityPage", "Objet / Coffre", nullptr));
        entityArchetypeComboBox->setItemText(4, QCoreApplication::translate("EntityPage", "Plateforme", nullptr));
        entityArchetypeComboBox->setItemText(5, QCoreApplication::translate("EntityPage", "D\303\251clencheur", nullptr));

        applyEntityArchetypeButton->setText(QCoreApplication::translate("EntityPage", "Appliquer au profil", nullptr));
        entityAdvancedTabs->setTabText(entityAdvancedTabs->indexOf(entityTemplateTab), QCoreApplication::translate("EntityPage", "Arch\303\251type", nullptr));
        entityAnimationProjectLabel->setText(QCoreApplication::translate("EntityPage", "Projet animation", nullptr));
        entityDefaultClipLabel->setText(QCoreApplication::translate("EntityPage", "Clip par d\303\251faut", nullptr));
        entityFightingCharacterLabel->setText(QCoreApplication::translate("EntityPage", "FightingCharacter", nullptr));
        entityAdvancedTabs->setTabText(entityAdvancedTabs->indexOf(entityLinksTab), QCoreApplication::translate("EntityPage", "Liens", nullptr));
        addEntityPropertyButton->setText(QCoreApplication::translate("EntityPage", "Ajouter", nullptr));
        removeEntityPropertyButton->setText(QCoreApplication::translate("EntityPage", "Supprimer", nullptr));
        entityAdvancedTabs->setTabText(entityAdvancedTabs->indexOf(entityPropertiesTab), QCoreApplication::translate("EntityPage", "Propri\303\251t\303\251s", nullptr));
        addEntitySoundButton->setText(QCoreApplication::translate("EntityPage", "Ajouter", nullptr));
        removeEntitySoundButton->setText(QCoreApplication::translate("EntityPage", "Supprimer", nullptr));
        entityAdvancedTabs->setTabText(entityAdvancedTabs->indexOf(entitySoundsTab), QCoreApplication::translate("EntityPage", "Audio", nullptr));
        addEntityEffectButton->setText(QCoreApplication::translate("EntityPage", "Ajouter", nullptr));
        removeEntityEffectButton->setText(QCoreApplication::translate("EntityPage", "Supprimer", nullptr));
        entityAdvancedTabs->setTabText(entityAdvancedTabs->indexOf(entityEffectsTab), QCoreApplication::translate("EntityPage", "VFX", nullptr));
        entityStatusLabel->setText(QCoreApplication::translate("EntityPage", "Ajoutez un collider pour commencer.", nullptr));
        (void)EntityPage;
    } // retranslateUi

};

namespace Ui {
    class EntityPage: public Ui_EntityPage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_ENTITYPAGE_H
