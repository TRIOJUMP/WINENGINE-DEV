/********************************************************************************
** Form generated from reading UI file 'WinToolsMainWindow.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_WINTOOLSMAINWINDOW_H
#define UI_WINTOOLSMAINWINDOW_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_WinToolsMainWindow
{
public:
    QWidget *centralWidget;
    QHBoxLayout *mainLayout;
    QVBoxLayout *navigationLayout;
    QLabel *brandLabel;
    QPushButton *homeNavButton;
    QPushButton *animationNavButton;
    QPushButton *levelNavButton;
    QPushButton *entityNavButton;
    QPushButton *audioNavButton;
    QPushButton *particlesNavButton;
    QPushButton *dataStudioNavButton;
    QPushButton *fightingCharacterNavButton;
    QPushButton *gameDataNavButton;
    QSpacerItem *navigationSpacer;
    QLabel *legacyNoteLabel;
    QStackedWidget *workspaceStack;
    QMenuBar *menuBar;
    QStatusBar *statusBar;

    void setupUi(QMainWindow *WinToolsMainWindow)
    {
        if (WinToolsMainWindow->objectName().isEmpty())
            WinToolsMainWindow->setObjectName("WinToolsMainWindow");
        WinToolsMainWindow->resize(1280, 800);
        WinToolsMainWindow->setMinimumSize(QSize(800, 500));
        centralWidget = new QWidget(WinToolsMainWindow);
        centralWidget->setObjectName("centralWidget");
        mainLayout = new QHBoxLayout(centralWidget);
        mainLayout->setSpacing(12);
        mainLayout->setObjectName("mainLayout");
        mainLayout->setContentsMargins(12, 12, 12, 12);
        navigationLayout = new QVBoxLayout();
        navigationLayout->setSpacing(6);
        navigationLayout->setObjectName("navigationLayout");
        brandLabel = new QLabel(centralWidget);
        brandLabel->setObjectName("brandLabel");
        brandLabel->setStyleSheet(QString::fromUtf8("font-size: 20px; font-weight: 700; padding: 8px 4px;"));

        navigationLayout->addWidget(brandLabel);

        homeNavButton = new QPushButton(centralWidget);
        homeNavButton->setObjectName("homeNavButton");

        navigationLayout->addWidget(homeNavButton);

        animationNavButton = new QPushButton(centralWidget);
        animationNavButton->setObjectName("animationNavButton");

        navigationLayout->addWidget(animationNavButton);

        levelNavButton = new QPushButton(centralWidget);
        levelNavButton->setObjectName("levelNavButton");

        navigationLayout->addWidget(levelNavButton);

        entityNavButton = new QPushButton(centralWidget);
        entityNavButton->setObjectName("entityNavButton");

        navigationLayout->addWidget(entityNavButton);

        audioNavButton = new QPushButton(centralWidget);
        audioNavButton->setObjectName("audioNavButton");

        navigationLayout->addWidget(audioNavButton);

        particlesNavButton = new QPushButton(centralWidget);
        particlesNavButton->setObjectName("particlesNavButton");

        navigationLayout->addWidget(particlesNavButton);

        dataStudioNavButton = new QPushButton(centralWidget);
        dataStudioNavButton->setObjectName("dataStudioNavButton");

        navigationLayout->addWidget(dataStudioNavButton);

        fightingCharacterNavButton = new QPushButton(centralWidget);
        fightingCharacterNavButton->setObjectName("fightingCharacterNavButton");

        navigationLayout->addWidget(fightingCharacterNavButton);

        gameDataNavButton = new QPushButton(centralWidget);
        gameDataNavButton->setObjectName("gameDataNavButton");

        navigationLayout->addWidget(gameDataNavButton);

        navigationSpacer = new QSpacerItem(20, 40, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        navigationLayout->addItem(navigationSpacer);

        legacyNoteLabel = new QLabel(centralWidget);
        legacyNoteLabel->setObjectName("legacyNoteLabel");
        legacyNoteLabel->setWordWrap(true);

        navigationLayout->addWidget(legacyNoteLabel);


        mainLayout->addLayout(navigationLayout);

        workspaceStack = new QStackedWidget(centralWidget);
        workspaceStack->setObjectName("workspaceStack");

        mainLayout->addWidget(workspaceStack);

        WinToolsMainWindow->setCentralWidget(centralWidget);
        menuBar = new QMenuBar(WinToolsMainWindow);
        menuBar->setObjectName("menuBar");
        WinToolsMainWindow->setMenuBar(menuBar);
        statusBar = new QStatusBar(WinToolsMainWindow);
        statusBar->setObjectName("statusBar");
        WinToolsMainWindow->setStatusBar(statusBar);

        retranslateUi(WinToolsMainWindow);

        QMetaObject::connectSlotsByName(WinToolsMainWindow);
    } // setupUi

    void retranslateUi(QMainWindow *WinToolsMainWindow)
    {
        WinToolsMainWindow->setWindowTitle(QCoreApplication::translate("WinToolsMainWindow", "WinTools \342\200\224 WinEngine", nullptr));
        brandLabel->setText(QCoreApplication::translate("WinToolsMainWindow", "WinTools", nullptr));
        homeNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "Accueil", nullptr));
        animationNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "Animation", nullptr));
        levelNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "Entit\303\251 / Niveau", nullptr));
        entityNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "Profil d\342\200\231entit\303\251", nullptr));
        audioNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "Audio", nullptr));
        particlesNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "Particules / VFX", nullptr));
        dataStudioNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "Studio Donn\303\251es", nullptr));
        fightingCharacterNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "FightingCharacter", nullptr));
        gameDataNavButton->setText(QCoreApplication::translate("WinToolsMainWindow", "Game / Story Data", nullptr));
        legacyNoteLabel->setText(QCoreApplication::translate("WinToolsMainWindow", "Limites connues : simulation de combat et \303\251diteurs visuels de graphe/sc\303\250ne restent \303\240 d\303\251velopper.", nullptr));
    } // retranslateUi

};

namespace Ui {
    class WinToolsMainWindow: public Ui_WinToolsMainWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_WINTOOLSMAINWINDOW_H
