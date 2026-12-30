/********************************************************************************
** Form generated from reading UI file 'HomePage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_HOMEPAGE_H
#define UI_HOMEPAGE_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_HomePage
{
public:
    QVBoxLayout *homeLayout;
    QLabel *homeTitle;
    QLabel *homeDescription;
    QGridLayout *actionsGrid;
    QPushButton *newAnimationButton;
    QPushButton *idlePresetButton;
    QPushButton *openAnimationButton;
    QPushButton *openLevelButton;
    QPushButton *openAudioButton;
    QPushButton *entityWorkspaceButton;
    QSpacerItem *homeSpacer;

    void setupUi(QWidget *HomePage)
    {
        if (HomePage->objectName().isEmpty())
            HomePage->setObjectName("HomePage");
        homeLayout = new QVBoxLayout(HomePage);
        homeLayout->setSpacing(18);
        homeLayout->setObjectName("homeLayout");
        homeLayout->setContentsMargins(28, 28, 28, 28);
        homeTitle = new QLabel(HomePage);
        homeTitle->setObjectName("homeTitle");
        homeTitle->setStyleSheet(QString::fromUtf8("font-size: 28px; font-weight: 700;"));

        homeLayout->addWidget(homeTitle);

        homeDescription = new QLabel(HomePage);
        homeDescription->setObjectName("homeDescription");
        homeDescription->setWordWrap(true);

        homeLayout->addWidget(homeDescription);

        actionsGrid = new QGridLayout();
        actionsGrid->setObjectName("actionsGrid");
        actionsGrid->setHorizontalSpacing(12);
        actionsGrid->setVerticalSpacing(12);
        newAnimationButton = new QPushButton(HomePage);
        newAnimationButton->setObjectName("newAnimationButton");
        newAnimationButton->setMinimumSize(QSize(200, 44));

        actionsGrid->addWidget(newAnimationButton, 0, 0, 1, 1);

        idlePresetButton = new QPushButton(HomePage);
        idlePresetButton->setObjectName("idlePresetButton");
        idlePresetButton->setMinimumSize(QSize(200, 44));

        actionsGrid->addWidget(idlePresetButton, 1, 0, 1, 1);

        openAnimationButton = new QPushButton(HomePage);
        openAnimationButton->setObjectName("openAnimationButton");
        openAnimationButton->setMinimumSize(QSize(200, 44));

        actionsGrid->addWidget(openAnimationButton, 2, 0, 1, 1);

        openLevelButton = new QPushButton(HomePage);
        openLevelButton->setObjectName("openLevelButton");
        openLevelButton->setMinimumSize(QSize(200, 44));

        actionsGrid->addWidget(openLevelButton, 3, 0, 1, 1);

        openAudioButton = new QPushButton(HomePage);
        openAudioButton->setObjectName("openAudioButton");
        openAudioButton->setMinimumSize(QSize(200, 44));

        actionsGrid->addWidget(openAudioButton, 4, 0, 1, 1);

        entityWorkspaceButton = new QPushButton(HomePage);
        entityWorkspaceButton->setObjectName("entityWorkspaceButton");
        entityWorkspaceButton->setMinimumSize(QSize(200, 44));

        actionsGrid->addWidget(entityWorkspaceButton, 5, 0, 1, 1);


        homeLayout->addLayout(actionsGrid);

        homeSpacer = new QSpacerItem(20, 40, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        homeLayout->addItem(homeSpacer);


        retranslateUi(HomePage);

        QMetaObject::connectSlotsByName(HomePage);
    } // setupUi

    void retranslateUi(QWidget *HomePage)
    {
        homeTitle->setText(QCoreApplication::translate("HomePage", "Que voulez-vous cr\303\251er ?", nullptr));
        homeDescription->setText(QCoreApplication::translate("HomePage", "WinTools relie vos fichiers aux syst\303\250mes de WinEngine.\n"
"Tiled reste l\342\200\231\303\251diteur de cartes : cette vue ajoute seulement les entit\303\251s runtime.", nullptr));
        newAnimationButton->setText(QCoreApplication::translate("HomePage", "Nouvelle animation vide", nullptr));
        idlePresetButton->setText(QCoreApplication::translate("HomePage", "Cr\303\251er depuis le preset Idle", nullptr));
        openAnimationButton->setText(QCoreApplication::translate("HomePage", "Ouvrir une animation\342\200\246", nullptr));
        openLevelButton->setText(QCoreApplication::translate("HomePage", "Ouvrir un niveau Tiled\342\200\246", nullptr));
        openAudioButton->setText(QCoreApplication::translate("HomePage", "Ouvrir le studio Audio", nullptr));
        entityWorkspaceButton->setText(QCoreApplication::translate("HomePage", "Cr\303\251er / ouvrir un profil d\342\200\231entit\303\251", nullptr));
        (void)HomePage;
    } // retranslateUi

};

namespace Ui {
    class HomePage: public Ui_HomePage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_HOMEPAGE_H
