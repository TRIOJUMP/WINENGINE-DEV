/********************************************************************************
** Form generated from reading UI file 'LevelPage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_LEVELPAGE_H
#define UI_LEVELPAGE_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_LevelPage
{
public:
    QVBoxLayout *levelLayout;
    QHBoxLayout *levelToolbar;
    QPushButton *openMapButton;
    QPushButton *saveMapButton;
    QPushButton *addEntityButton;
    QPushButton *removeEntityButton;
    QLabel *levelMapLabel;
    QSplitter *levelSplitter;
    QWidget *levelViewportHost;
    QWidget *entityPanel;
    QVBoxLayout *entityPanelLayout;
    QLabel *entitiesTitle;
    QListWidget *entityList;
    QGroupBox *entityPropertiesGroup;
    QFormLayout *entityPropertiesLayout;
    QLabel *entityNameLabel;
    QLineEdit *entityNameEdit;
    QLabel *entityTypeLabel;
    QLineEdit *entityTypeEdit;
    QLabel *levelStatusLabel;

    void setupUi(QWidget *LevelPage)
    {
        if (LevelPage->objectName().isEmpty())
            LevelPage->setObjectName("LevelPage");
        levelLayout = new QVBoxLayout(LevelPage);
        levelLayout->setObjectName("levelLayout");
        levelToolbar = new QHBoxLayout();
        levelToolbar->setObjectName("levelToolbar");
        openMapButton = new QPushButton(LevelPage);
        openMapButton->setObjectName("openMapButton");

        levelToolbar->addWidget(openMapButton);

        saveMapButton = new QPushButton(LevelPage);
        saveMapButton->setObjectName("saveMapButton");

        levelToolbar->addWidget(saveMapButton);

        addEntityButton = new QPushButton(LevelPage);
        addEntityButton->setObjectName("addEntityButton");

        levelToolbar->addWidget(addEntityButton);

        removeEntityButton = new QPushButton(LevelPage);
        removeEntityButton->setObjectName("removeEntityButton");

        levelToolbar->addWidget(removeEntityButton);


        levelLayout->addLayout(levelToolbar);

        levelMapLabel = new QLabel(LevelPage);
        levelMapLabel->setObjectName("levelMapLabel");

        levelLayout->addWidget(levelMapLabel);

        levelSplitter = new QSplitter(LevelPage);
        levelSplitter->setObjectName("levelSplitter");
        levelSplitter->setOrientation(Qt::Horizontal);
        levelViewportHost = new QWidget(levelSplitter);
        levelViewportHost->setObjectName("levelViewportHost");
        levelSplitter->addWidget(levelViewportHost);
        entityPanel = new QWidget(levelSplitter);
        entityPanel->setObjectName("entityPanel");
        entityPanel->setMaximumSize(QSize(280, 16777215));
        entityPanelLayout = new QVBoxLayout(entityPanel);
        entityPanelLayout->setObjectName("entityPanelLayout");
        entityPanelLayout->setContentsMargins(0, 0, 0, 0);
        entitiesTitle = new QLabel(entityPanel);
        entitiesTitle->setObjectName("entitiesTitle");
        entitiesTitle->setWordWrap(true);

        entityPanelLayout->addWidget(entitiesTitle);

        entityList = new QListWidget(entityPanel);
        entityList->setObjectName("entityList");

        entityPanelLayout->addWidget(entityList);

        entityPropertiesGroup = new QGroupBox(entityPanel);
        entityPropertiesGroup->setObjectName("entityPropertiesGroup");
        entityPropertiesLayout = new QFormLayout(entityPropertiesGroup);
        entityPropertiesLayout->setObjectName("entityPropertiesLayout");
        entityNameLabel = new QLabel(entityPropertiesGroup);
        entityNameLabel->setObjectName("entityNameLabel");

        entityPropertiesLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, entityNameLabel);

        entityNameEdit = new QLineEdit(entityPropertiesGroup);
        entityNameEdit->setObjectName("entityNameEdit");

        entityPropertiesLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, entityNameEdit);

        entityTypeLabel = new QLabel(entityPropertiesGroup);
        entityTypeLabel->setObjectName("entityTypeLabel");

        entityPropertiesLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, entityTypeLabel);

        entityTypeEdit = new QLineEdit(entityPropertiesGroup);
        entityTypeEdit->setObjectName("entityTypeEdit");

        entityPropertiesLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, entityTypeEdit);


        entityPanelLayout->addWidget(entityPropertiesGroup);

        levelSplitter->addWidget(entityPanel);

        levelLayout->addWidget(levelSplitter);

        levelStatusLabel = new QLabel(LevelPage);
        levelStatusLabel->setObjectName("levelStatusLabel");
        levelStatusLabel->setWordWrap(true);

        levelLayout->addWidget(levelStatusLabel);


        retranslateUi(LevelPage);

        QMetaObject::connectSlotsByName(LevelPage);
    } // setupUi

    void retranslateUi(QWidget *LevelPage)
    {
        openMapButton->setText(QCoreApplication::translate("LevelPage", "Ouvrir TMX\342\200\246", nullptr));
        saveMapButton->setText(QCoreApplication::translate("LevelPage", "Enregistrer les entit\303\251s runtime dans TMX", nullptr));
        addEntityButton->setText(QCoreApplication::translate("LevelPage", "Ajouter entit\303\251", nullptr));
        removeEntityButton->setText(QCoreApplication::translate("LevelPage", "Supprimer entit\303\251", nullptr));
        levelMapLabel->setText(QCoreApplication::translate("LevelPage", "Aucune carte charg\303\251e \342\200\224 \303\251dition des tuiles dans Tiled.", nullptr));
        entitiesTitle->setText(QCoreApplication::translate("LevelPage", "Entit\303\251s runtime (non peintes dans la tilemap)", nullptr));
        entityPropertiesGroup->setTitle(QCoreApplication::translate("LevelPage", "Propri\303\251t\303\251s runtime", nullptr));
        entityNameLabel->setText(QCoreApplication::translate("LevelPage", "Nom", nullptr));
        entityTypeLabel->setText(QCoreApplication::translate("LevelPage", "Type moteur", nullptr));
        levelStatusLabel->setText(QCoreApplication::translate("LevelPage", "Chargez un fichier .tmx cr\303\251\303\251 dans Tiled.", nullptr));
        (void)LevelPage;
    } // retranslateUi

};

namespace Ui {
    class LevelPage: public Ui_LevelPage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_LEVELPAGE_H
