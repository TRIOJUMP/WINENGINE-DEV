/********************************************************************************
** Form generated from reading UI file 'GameDataPage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_GAMEDATAPAGE_H
#define UI_GAMEDATAPAGE_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_GameDataPage
{
public:
    QVBoxLayout *gameDataLayout;
    QLabel *gameDataTitle;
    QLabel *gameDataHelp;
    QHBoxLayout *gameDataToolbar;
    QPushButton *newGameDataDocumentButton;
    QPushButton *openGameDataDocumentButton;
    QPushButton *saveGameDataDocumentButton;
    QPushButton *saveAsGameDataDocumentButton;
    QTabWidget *gameDataTabs;
    QWidget *dialoguesTab;
    QHBoxLayout *dialoguesLayout;
    QVBoxLayout *dialoguesListLayout;
    QListWidget *dialogueObjectList;
    QHBoxLayout *dialoguesButtons;
    QPushButton *addDialogueObjectButton;
    QPushButton *removeDialogueObjectButton;
    QVBoxLayout *dialoguesEditorLayout;
    QPlainTextEdit *dialogueJsonEdit;
    QPushButton *applyDialogueJsonButton;
    QWidget *questsTab;
    QHBoxLayout *questsLayout;
    QVBoxLayout *questsListLayout;
    QListWidget *questObjectList;
    QHBoxLayout *questsButtons;
    QPushButton *addQuestObjectButton;
    QPushButton *removeQuestObjectButton;
    QVBoxLayout *questsEditorLayout;
    QPlainTextEdit *questJsonEdit;
    QPushButton *applyQuestJsonButton;
    QWidget *achievementsTab;
    QHBoxLayout *achievementsLayout;
    QVBoxLayout *achievementsListLayout;
    QListWidget *achievementObjectList;
    QHBoxLayout *achievementsButtons;
    QPushButton *addAchievementObjectButton;
    QPushButton *removeAchievementObjectButton;
    QVBoxLayout *achievementsEditorLayout;
    QPlainTextEdit *achievementJsonEdit;
    QPushButton *applyAchievementJsonButton;
    QWidget *transitionsTab;
    QHBoxLayout *transitionsLayout;
    QVBoxLayout *transitionsListLayout;
    QListWidget *transitionObjectList;
    QHBoxLayout *transitionsButtons;
    QPushButton *addTransitionObjectButton;
    QPushButton *removeTransitionObjectButton;
    QVBoxLayout *transitionsEditorLayout;
    QPlainTextEdit *transitionJsonEdit;
    QPushButton *applyTransitionJsonButton;
    QWidget *lightNovelCharactersTab;
    QHBoxLayout *lightNovelCharactersLayout;
    QVBoxLayout *lightNovelCharactersListLayout;
    QListWidget *lightNovelCharacterList;
    QHBoxLayout *lightNovelCharactersButtons;
    QPushButton *addLightNovelCharacterButton;
    QPushButton *removeLightNovelCharacterButton;
    QVBoxLayout *lightNovelCharactersEditorLayout;
    QPlainTextEdit *lightNovelCharacterJsonEdit;
    QPushButton *applyLightNovelCharacterJsonButton;
    QWidget *lightNovelScenesTab;
    QHBoxLayout *lightNovelScenesLayout;
    QVBoxLayout *lightNovelScenesListLayout;
    QListWidget *lightNovelSceneList;
    QHBoxLayout *lightNovelScenesButtons;
    QPushButton *addLightNovelSceneButton;
    QPushButton *removeLightNovelSceneButton;
    QVBoxLayout *lightNovelScenesEditorLayout;
    QPlainTextEdit *lightNovelSceneJsonEdit;
    QPushButton *applyLightNovelSceneJsonButton;
    QLabel *gameDataStatusLabel;

    void setupUi(QWidget *GameDataPage)
    {
        if (GameDataPage->objectName().isEmpty())
            GameDataPage->setObjectName("GameDataPage");
        gameDataLayout = new QVBoxLayout(GameDataPage);
        gameDataLayout->setObjectName("gameDataLayout");
        gameDataTitle = new QLabel(GameDataPage);
        gameDataTitle->setObjectName("gameDataTitle");
        gameDataTitle->setStyleSheet(QString::fromUtf8("font-size: 22px; font-weight: 700;"));

        gameDataLayout->addWidget(gameDataTitle);

        gameDataHelp = new QLabel(GameDataPage);
        gameDataHelp->setObjectName("gameDataHelp");
        gameDataHelp->setWordWrap(true);

        gameDataLayout->addWidget(gameDataHelp);

        gameDataToolbar = new QHBoxLayout();
        gameDataToolbar->setObjectName("gameDataToolbar");
        newGameDataDocumentButton = new QPushButton(GameDataPage);
        newGameDataDocumentButton->setObjectName("newGameDataDocumentButton");

        gameDataToolbar->addWidget(newGameDataDocumentButton);

        openGameDataDocumentButton = new QPushButton(GameDataPage);
        openGameDataDocumentButton->setObjectName("openGameDataDocumentButton");

        gameDataToolbar->addWidget(openGameDataDocumentButton);

        saveGameDataDocumentButton = new QPushButton(GameDataPage);
        saveGameDataDocumentButton->setObjectName("saveGameDataDocumentButton");

        gameDataToolbar->addWidget(saveGameDataDocumentButton);

        saveAsGameDataDocumentButton = new QPushButton(GameDataPage);
        saveAsGameDataDocumentButton->setObjectName("saveAsGameDataDocumentButton");

        gameDataToolbar->addWidget(saveAsGameDataDocumentButton);


        gameDataLayout->addLayout(gameDataToolbar);

        gameDataTabs = new QTabWidget(GameDataPage);
        gameDataTabs->setObjectName("gameDataTabs");
        dialoguesTab = new QWidget();
        dialoguesTab->setObjectName("dialoguesTab");
        dialoguesLayout = new QHBoxLayout(dialoguesTab);
        dialoguesLayout->setObjectName("dialoguesLayout");
        dialoguesListLayout = new QVBoxLayout();
        dialoguesListLayout->setObjectName("dialoguesListLayout");
        dialogueObjectList = new QListWidget(dialoguesTab);
        dialogueObjectList->setObjectName("dialogueObjectList");

        dialoguesListLayout->addWidget(dialogueObjectList);

        dialoguesButtons = new QHBoxLayout();
        dialoguesButtons->setObjectName("dialoguesButtons");
        addDialogueObjectButton = new QPushButton(dialoguesTab);
        addDialogueObjectButton->setObjectName("addDialogueObjectButton");

        dialoguesButtons->addWidget(addDialogueObjectButton);

        removeDialogueObjectButton = new QPushButton(dialoguesTab);
        removeDialogueObjectButton->setObjectName("removeDialogueObjectButton");

        dialoguesButtons->addWidget(removeDialogueObjectButton);


        dialoguesListLayout->addLayout(dialoguesButtons);


        dialoguesLayout->addLayout(dialoguesListLayout);

        dialoguesEditorLayout = new QVBoxLayout();
        dialoguesEditorLayout->setObjectName("dialoguesEditorLayout");
        dialogueJsonEdit = new QPlainTextEdit(dialoguesTab);
        dialogueJsonEdit->setObjectName("dialogueJsonEdit");

        dialoguesEditorLayout->addWidget(dialogueJsonEdit);

        applyDialogueJsonButton = new QPushButton(dialoguesTab);
        applyDialogueJsonButton->setObjectName("applyDialogueJsonButton");

        dialoguesEditorLayout->addWidget(applyDialogueJsonButton);


        dialoguesLayout->addLayout(dialoguesEditorLayout);

        gameDataTabs->addTab(dialoguesTab, QString());
        questsTab = new QWidget();
        questsTab->setObjectName("questsTab");
        questsLayout = new QHBoxLayout(questsTab);
        questsLayout->setObjectName("questsLayout");
        questsListLayout = new QVBoxLayout();
        questsListLayout->setObjectName("questsListLayout");
        questObjectList = new QListWidget(questsTab);
        questObjectList->setObjectName("questObjectList");

        questsListLayout->addWidget(questObjectList);

        questsButtons = new QHBoxLayout();
        questsButtons->setObjectName("questsButtons");
        addQuestObjectButton = new QPushButton(questsTab);
        addQuestObjectButton->setObjectName("addQuestObjectButton");

        questsButtons->addWidget(addQuestObjectButton);

        removeQuestObjectButton = new QPushButton(questsTab);
        removeQuestObjectButton->setObjectName("removeQuestObjectButton");

        questsButtons->addWidget(removeQuestObjectButton);


        questsListLayout->addLayout(questsButtons);


        questsLayout->addLayout(questsListLayout);

        questsEditorLayout = new QVBoxLayout();
        questsEditorLayout->setObjectName("questsEditorLayout");
        questJsonEdit = new QPlainTextEdit(questsTab);
        questJsonEdit->setObjectName("questJsonEdit");

        questsEditorLayout->addWidget(questJsonEdit);

        applyQuestJsonButton = new QPushButton(questsTab);
        applyQuestJsonButton->setObjectName("applyQuestJsonButton");

        questsEditorLayout->addWidget(applyQuestJsonButton);


        questsLayout->addLayout(questsEditorLayout);

        gameDataTabs->addTab(questsTab, QString());
        achievementsTab = new QWidget();
        achievementsTab->setObjectName("achievementsTab");
        achievementsLayout = new QHBoxLayout(achievementsTab);
        achievementsLayout->setObjectName("achievementsLayout");
        achievementsListLayout = new QVBoxLayout();
        achievementsListLayout->setObjectName("achievementsListLayout");
        achievementObjectList = new QListWidget(achievementsTab);
        achievementObjectList->setObjectName("achievementObjectList");

        achievementsListLayout->addWidget(achievementObjectList);

        achievementsButtons = new QHBoxLayout();
        achievementsButtons->setObjectName("achievementsButtons");
        addAchievementObjectButton = new QPushButton(achievementsTab);
        addAchievementObjectButton->setObjectName("addAchievementObjectButton");

        achievementsButtons->addWidget(addAchievementObjectButton);

        removeAchievementObjectButton = new QPushButton(achievementsTab);
        removeAchievementObjectButton->setObjectName("removeAchievementObjectButton");

        achievementsButtons->addWidget(removeAchievementObjectButton);


        achievementsListLayout->addLayout(achievementsButtons);


        achievementsLayout->addLayout(achievementsListLayout);

        achievementsEditorLayout = new QVBoxLayout();
        achievementsEditorLayout->setObjectName("achievementsEditorLayout");
        achievementJsonEdit = new QPlainTextEdit(achievementsTab);
        achievementJsonEdit->setObjectName("achievementJsonEdit");

        achievementsEditorLayout->addWidget(achievementJsonEdit);

        applyAchievementJsonButton = new QPushButton(achievementsTab);
        applyAchievementJsonButton->setObjectName("applyAchievementJsonButton");

        achievementsEditorLayout->addWidget(applyAchievementJsonButton);


        achievementsLayout->addLayout(achievementsEditorLayout);

        gameDataTabs->addTab(achievementsTab, QString());
        transitionsTab = new QWidget();
        transitionsTab->setObjectName("transitionsTab");
        transitionsLayout = new QHBoxLayout(transitionsTab);
        transitionsLayout->setObjectName("transitionsLayout");
        transitionsListLayout = new QVBoxLayout();
        transitionsListLayout->setObjectName("transitionsListLayout");
        transitionObjectList = new QListWidget(transitionsTab);
        transitionObjectList->setObjectName("transitionObjectList");

        transitionsListLayout->addWidget(transitionObjectList);

        transitionsButtons = new QHBoxLayout();
        transitionsButtons->setObjectName("transitionsButtons");
        addTransitionObjectButton = new QPushButton(transitionsTab);
        addTransitionObjectButton->setObjectName("addTransitionObjectButton");

        transitionsButtons->addWidget(addTransitionObjectButton);

        removeTransitionObjectButton = new QPushButton(transitionsTab);
        removeTransitionObjectButton->setObjectName("removeTransitionObjectButton");

        transitionsButtons->addWidget(removeTransitionObjectButton);


        transitionsListLayout->addLayout(transitionsButtons);


        transitionsLayout->addLayout(transitionsListLayout);

        transitionsEditorLayout = new QVBoxLayout();
        transitionsEditorLayout->setObjectName("transitionsEditorLayout");
        transitionJsonEdit = new QPlainTextEdit(transitionsTab);
        transitionJsonEdit->setObjectName("transitionJsonEdit");

        transitionsEditorLayout->addWidget(transitionJsonEdit);

        applyTransitionJsonButton = new QPushButton(transitionsTab);
        applyTransitionJsonButton->setObjectName("applyTransitionJsonButton");

        transitionsEditorLayout->addWidget(applyTransitionJsonButton);


        transitionsLayout->addLayout(transitionsEditorLayout);

        gameDataTabs->addTab(transitionsTab, QString());
        lightNovelCharactersTab = new QWidget();
        lightNovelCharactersTab->setObjectName("lightNovelCharactersTab");
        lightNovelCharactersLayout = new QHBoxLayout(lightNovelCharactersTab);
        lightNovelCharactersLayout->setObjectName("lightNovelCharactersLayout");
        lightNovelCharactersListLayout = new QVBoxLayout();
        lightNovelCharactersListLayout->setObjectName("lightNovelCharactersListLayout");
        lightNovelCharacterList = new QListWidget(lightNovelCharactersTab);
        lightNovelCharacterList->setObjectName("lightNovelCharacterList");

        lightNovelCharactersListLayout->addWidget(lightNovelCharacterList);

        lightNovelCharactersButtons = new QHBoxLayout();
        lightNovelCharactersButtons->setObjectName("lightNovelCharactersButtons");
        addLightNovelCharacterButton = new QPushButton(lightNovelCharactersTab);
        addLightNovelCharacterButton->setObjectName("addLightNovelCharacterButton");

        lightNovelCharactersButtons->addWidget(addLightNovelCharacterButton);

        removeLightNovelCharacterButton = new QPushButton(lightNovelCharactersTab);
        removeLightNovelCharacterButton->setObjectName("removeLightNovelCharacterButton");

        lightNovelCharactersButtons->addWidget(removeLightNovelCharacterButton);


        lightNovelCharactersListLayout->addLayout(lightNovelCharactersButtons);


        lightNovelCharactersLayout->addLayout(lightNovelCharactersListLayout);

        lightNovelCharactersEditorLayout = new QVBoxLayout();
        lightNovelCharactersEditorLayout->setObjectName("lightNovelCharactersEditorLayout");
        lightNovelCharacterJsonEdit = new QPlainTextEdit(lightNovelCharactersTab);
        lightNovelCharacterJsonEdit->setObjectName("lightNovelCharacterJsonEdit");

        lightNovelCharactersEditorLayout->addWidget(lightNovelCharacterJsonEdit);

        applyLightNovelCharacterJsonButton = new QPushButton(lightNovelCharactersTab);
        applyLightNovelCharacterJsonButton->setObjectName("applyLightNovelCharacterJsonButton");

        lightNovelCharactersEditorLayout->addWidget(applyLightNovelCharacterJsonButton);


        lightNovelCharactersLayout->addLayout(lightNovelCharactersEditorLayout);

        gameDataTabs->addTab(lightNovelCharactersTab, QString());
        lightNovelScenesTab = new QWidget();
        lightNovelScenesTab->setObjectName("lightNovelScenesTab");
        lightNovelScenesLayout = new QHBoxLayout(lightNovelScenesTab);
        lightNovelScenesLayout->setObjectName("lightNovelScenesLayout");
        lightNovelScenesListLayout = new QVBoxLayout();
        lightNovelScenesListLayout->setObjectName("lightNovelScenesListLayout");
        lightNovelSceneList = new QListWidget(lightNovelScenesTab);
        lightNovelSceneList->setObjectName("lightNovelSceneList");

        lightNovelScenesListLayout->addWidget(lightNovelSceneList);

        lightNovelScenesButtons = new QHBoxLayout();
        lightNovelScenesButtons->setObjectName("lightNovelScenesButtons");
        addLightNovelSceneButton = new QPushButton(lightNovelScenesTab);
        addLightNovelSceneButton->setObjectName("addLightNovelSceneButton");

        lightNovelScenesButtons->addWidget(addLightNovelSceneButton);

        removeLightNovelSceneButton = new QPushButton(lightNovelScenesTab);
        removeLightNovelSceneButton->setObjectName("removeLightNovelSceneButton");

        lightNovelScenesButtons->addWidget(removeLightNovelSceneButton);


        lightNovelScenesListLayout->addLayout(lightNovelScenesButtons);


        lightNovelScenesLayout->addLayout(lightNovelScenesListLayout);

        lightNovelScenesEditorLayout = new QVBoxLayout();
        lightNovelScenesEditorLayout->setObjectName("lightNovelScenesEditorLayout");
        lightNovelSceneJsonEdit = new QPlainTextEdit(lightNovelScenesTab);
        lightNovelSceneJsonEdit->setObjectName("lightNovelSceneJsonEdit");

        lightNovelScenesEditorLayout->addWidget(lightNovelSceneJsonEdit);

        applyLightNovelSceneJsonButton = new QPushButton(lightNovelScenesTab);
        applyLightNovelSceneJsonButton->setObjectName("applyLightNovelSceneJsonButton");

        lightNovelScenesEditorLayout->addWidget(applyLightNovelSceneJsonButton);


        lightNovelScenesLayout->addLayout(lightNovelScenesEditorLayout);

        gameDataTabs->addTab(lightNovelScenesTab, QString());

        gameDataLayout->addWidget(gameDataTabs);

        gameDataStatusLabel = new QLabel(GameDataPage);
        gameDataStatusLabel->setObjectName("gameDataStatusLabel");
        gameDataStatusLabel->setWordWrap(true);

        gameDataLayout->addWidget(gameDataStatusLabel);


        retranslateUi(GameDataPage);

        QMetaObject::connectSlotsByName(GameDataPage);
    } // setupUi

    void retranslateUi(QWidget *GameDataPage)
    {
        gameDataTitle->setText(QCoreApplication::translate("GameDataPage", "WinEngine Data Authoring", nullptr));
        gameDataHelp->setText(QCoreApplication::translate("GameDataPage", "Edit complete engine data objects, including nested choices, objectives, rewards, and custom values. Apply validates the complete document model before accepting JSON.", nullptr));
        newGameDataDocumentButton->setText(QCoreApplication::translate("GameDataPage", "New shared document", nullptr));
        openGameDataDocumentButton->setText(QCoreApplication::translate("GameDataPage", "Open .wtdata.json\342\200\246", nullptr));
        saveGameDataDocumentButton->setText(QCoreApplication::translate("GameDataPage", "Save", nullptr));
        saveAsGameDataDocumentButton->setText(QCoreApplication::translate("GameDataPage", "Save as\342\200\246", nullptr));
        addDialogueObjectButton->setText(QCoreApplication::translate("GameDataPage", "Add dialogue", nullptr));
        removeDialogueObjectButton->setText(QCoreApplication::translate("GameDataPage", "Remove", nullptr));
        dialogueJsonEdit->setPlaceholderText(QCoreApplication::translate("GameDataPage", "Selected dialogue node as JSON", nullptr));
        applyDialogueJsonButton->setText(QCoreApplication::translate("GameDataPage", "Apply and validate", nullptr));
        gameDataTabs->setTabText(gameDataTabs->indexOf(dialoguesTab), QCoreApplication::translate("GameDataPage", "Dialogues", nullptr));
        addQuestObjectButton->setText(QCoreApplication::translate("GameDataPage", "Add quest", nullptr));
        removeQuestObjectButton->setText(QCoreApplication::translate("GameDataPage", "Remove", nullptr));
        questJsonEdit->setPlaceholderText(QCoreApplication::translate("GameDataPage", "Selected quest, objectives, rewards and prerequisites as JSON", nullptr));
        applyQuestJsonButton->setText(QCoreApplication::translate("GameDataPage", "Apply and validate", nullptr));
        gameDataTabs->setTabText(gameDataTabs->indexOf(questsTab), QCoreApplication::translate("GameDataPage", "Quests", nullptr));
        addAchievementObjectButton->setText(QCoreApplication::translate("GameDataPage", "Add achievement", nullptr));
        removeAchievementObjectButton->setText(QCoreApplication::translate("GameDataPage", "Remove", nullptr));
        achievementJsonEdit->setPlaceholderText(QCoreApplication::translate("GameDataPage", "Selected achievement and rewards as JSON", nullptr));
        applyAchievementJsonButton->setText(QCoreApplication::translate("GameDataPage", "Apply and validate", nullptr));
        gameDataTabs->setTabText(gameDataTabs->indexOf(achievementsTab), QCoreApplication::translate("GameDataPage", "Achievements", nullptr));
        addTransitionObjectButton->setText(QCoreApplication::translate("GameDataPage", "Add preset", nullptr));
        removeTransitionObjectButton->setText(QCoreApplication::translate("GameDataPage", "Remove", nullptr));
        transitionJsonEdit->setPlaceholderText(QCoreApplication::translate("GameDataPage", "Selected engine transition/effect preset as JSON", nullptr));
        applyTransitionJsonButton->setText(QCoreApplication::translate("GameDataPage", "Apply and validate", nullptr));
        gameDataTabs->setTabText(gameDataTabs->indexOf(transitionsTab), QCoreApplication::translate("GameDataPage", "Transitions / effects", nullptr));
        addLightNovelCharacterButton->setText(QCoreApplication::translate("GameDataPage", "Add character", nullptr));
        removeLightNovelCharacterButton->setText(QCoreApplication::translate("GameDataPage", "Remove", nullptr));
        lightNovelCharacterJsonEdit->setPlaceholderText(QCoreApplication::translate("GameDataPage", "Selected light-novel character, expressions and color as JSON", nullptr));
        applyLightNovelCharacterJsonButton->setText(QCoreApplication::translate("GameDataPage", "Apply and validate", nullptr));
        gameDataTabs->setTabText(gameDataTabs->indexOf(lightNovelCharactersTab), QCoreApplication::translate("GameDataPage", "Light-novel characters", nullptr));
        addLightNovelSceneButton->setText(QCoreApplication::translate("GameDataPage", "Add scene", nullptr));
        removeLightNovelSceneButton->setText(QCoreApplication::translate("GameDataPage", "Remove", nullptr));
        lightNovelSceneJsonEdit->setPlaceholderText(QCoreApplication::translate("GameDataPage", "Selected scene, lines, commands and choices as JSON", nullptr));
        applyLightNovelSceneJsonButton->setText(QCoreApplication::translate("GameDataPage", "Apply and validate", nullptr));
        gameDataTabs->setTabText(gameDataTabs->indexOf(lightNovelScenesTab), QCoreApplication::translate("GameDataPage", "Light-novel scenes", nullptr));
        gameDataStatusLabel->setText(QCoreApplication::translate("GameDataPage", "Changes share the Data Studio document and persist in .wtdata.json.", nullptr));
        (void)GameDataPage;
    } // retranslateUi

};

namespace Ui {
    class GameDataPage: public Ui_GameDataPage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_GAMEDATAPAGE_H
