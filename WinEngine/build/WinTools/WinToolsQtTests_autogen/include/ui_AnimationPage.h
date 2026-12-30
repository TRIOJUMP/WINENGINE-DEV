/********************************************************************************
** Form generated from reading UI file 'AnimationPage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_ANIMATIONPAGE_H
#define UI_ANIMATIONPAGE_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_AnimationPage
{
public:
    QVBoxLayout *animationLayout;
    QHBoxLayout *animationToolbar;
    QPushButton *emptyAnimationButton;
    QPushButton *idlePresetButton;
    QPushButton *openAnimationButton;
    QPushButton *saveAnimationButton;
    QPushButton *saveAsAnimationButton;
    QSpacerItem *animationToolbarSpacer;
    QHBoxLayout *clipNameLayout;
    QLabel *clipNameLabel;
    QLineEdit *clipNameEdit;
    QLabel *spriteSheetLabel;
    QSplitter *animationSplitter;
    QWidget *framePanel;
    QVBoxLayout *framePanelLayout;
    QLabel *framesTitle;
    QListWidget *frameList;
    QHBoxLayout *frameCrudLayout;
    QPushButton *addFrameButton;
    QPushButton *removeFrameButton;
    QGridLayout *cutterLayout;
    QLabel *cutterFrameSizeLabel;
    QSpinBox *cutterFrameWidthSpinBox;
    QSpinBox *cutterFrameHeightSpinBox;
    QLabel *cutterGridLabel;
    QSpinBox *cutterColumnsSpinBox;
    QSpinBox *cutterRowsSpinBox;
    QLabel *cutterModeLabel;
    QComboBox *cutterModeComboBox;
    QPushButton *cutSpritesheetButton;
    QSlider *animationTimelineSlider;
    QHBoxLayout *durationLayout;
    QLabel *frameDurationLabel;
    QDoubleSpinBox *frameDurationSpinBox;
    QGroupBox *framePropertiesGroup;
    QFormLayout *framePropertiesLayout;
    QLabel *frameNameLabel;
    QLineEdit *frameNameEdit;
    QLabel *frameRectXLabel;
    QHBoxLayout *frameRectOriginLayout;
    QSpinBox *frameXSpinBox;
    QSpinBox *frameYSpinBox;
    QLabel *frameRectWidthLabel;
    QHBoxLayout *frameRectSizeLayout;
    QSpinBox *frameWidthSpinBox;
    QSpinBox *frameHeightSpinBox;
    QLabel *framePivotXLabel;
    QHBoxLayout *framePivotLayout;
    QDoubleSpinBox *framePivotXSpinBox;
    QDoubleSpinBox *framePivotYSpinBox;
    QWidget *previewPanel;
    QVBoxLayout *previewPanelLayout;
    QLabel *previewTitle;
    QHBoxLayout *animationPlaybackLayout;
    QPushButton *playAnimationButton;
    QCheckBox *onionSkinCheckBox;
    QSpacerItem *playbackSpacer;
    QWidget *animationViewportHost;
    QLabel *animationStatusLabel;

    void setupUi(QWidget *AnimationPage)
    {
        if (AnimationPage->objectName().isEmpty())
            AnimationPage->setObjectName("AnimationPage");
        animationLayout = new QVBoxLayout(AnimationPage);
        animationLayout->setObjectName("animationLayout");
        animationToolbar = new QHBoxLayout();
        animationToolbar->setObjectName("animationToolbar");
        emptyAnimationButton = new QPushButton(AnimationPage);
        emptyAnimationButton->setObjectName("emptyAnimationButton");

        animationToolbar->addWidget(emptyAnimationButton);

        idlePresetButton = new QPushButton(AnimationPage);
        idlePresetButton->setObjectName("idlePresetButton");

        animationToolbar->addWidget(idlePresetButton);

        openAnimationButton = new QPushButton(AnimationPage);
        openAnimationButton->setObjectName("openAnimationButton");

        animationToolbar->addWidget(openAnimationButton);

        saveAnimationButton = new QPushButton(AnimationPage);
        saveAnimationButton->setObjectName("saveAnimationButton");

        animationToolbar->addWidget(saveAnimationButton);

        saveAsAnimationButton = new QPushButton(AnimationPage);
        saveAsAnimationButton->setObjectName("saveAsAnimationButton");

        animationToolbar->addWidget(saveAsAnimationButton);

        animationToolbarSpacer = new QSpacerItem(24, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);

        animationToolbar->addItem(animationToolbarSpacer);


        animationLayout->addLayout(animationToolbar);

        clipNameLayout = new QHBoxLayout();
        clipNameLayout->setObjectName("clipNameLayout");
        clipNameLabel = new QLabel(AnimationPage);
        clipNameLabel->setObjectName("clipNameLabel");

        clipNameLayout->addWidget(clipNameLabel);

        clipNameEdit = new QLineEdit(AnimationPage);
        clipNameEdit->setObjectName("clipNameEdit");

        clipNameLayout->addWidget(clipNameEdit);

        spriteSheetLabel = new QLabel(AnimationPage);
        spriteSheetLabel->setObjectName("spriteSheetLabel");

        clipNameLayout->addWidget(spriteSheetLabel);


        animationLayout->addLayout(clipNameLayout);

        animationSplitter = new QSplitter(AnimationPage);
        animationSplitter->setObjectName("animationSplitter");
        animationSplitter->setOrientation(Qt::Horizontal);
        framePanel = new QWidget(animationSplitter);
        framePanel->setObjectName("framePanel");
        framePanelLayout = new QVBoxLayout(framePanel);
        framePanelLayout->setObjectName("framePanelLayout");
        framePanelLayout->setContentsMargins(0, 0, 0, 0);
        framesTitle = new QLabel(framePanel);
        framesTitle->setObjectName("framesTitle");

        framePanelLayout->addWidget(framesTitle);

        frameList = new QListWidget(framePanel);
        frameList->setObjectName("frameList");

        framePanelLayout->addWidget(frameList);

        frameCrudLayout = new QHBoxLayout();
        frameCrudLayout->setObjectName("frameCrudLayout");
        addFrameButton = new QPushButton(framePanel);
        addFrameButton->setObjectName("addFrameButton");

        frameCrudLayout->addWidget(addFrameButton);

        removeFrameButton = new QPushButton(framePanel);
        removeFrameButton->setObjectName("removeFrameButton");

        frameCrudLayout->addWidget(removeFrameButton);


        framePanelLayout->addLayout(frameCrudLayout);

        cutterLayout = new QGridLayout();
        cutterLayout->setObjectName("cutterLayout");
        cutterFrameSizeLabel = new QLabel(framePanel);
        cutterFrameSizeLabel->setObjectName("cutterFrameSizeLabel");

        cutterLayout->addWidget(cutterFrameSizeLabel, 0, 0, 1, 1);

        cutterFrameWidthSpinBox = new QSpinBox(framePanel);
        cutterFrameWidthSpinBox->setObjectName("cutterFrameWidthSpinBox");
        cutterFrameWidthSpinBox->setMinimum(1);
        cutterFrameWidthSpinBox->setMaximum(100000);
        cutterFrameWidthSpinBox->setValue(16);

        cutterLayout->addWidget(cutterFrameWidthSpinBox, 0, 1, 1, 1);

        cutterFrameHeightSpinBox = new QSpinBox(framePanel);
        cutterFrameHeightSpinBox->setObjectName("cutterFrameHeightSpinBox");
        cutterFrameHeightSpinBox->setMinimum(1);
        cutterFrameHeightSpinBox->setMaximum(100000);
        cutterFrameHeightSpinBox->setValue(16);

        cutterLayout->addWidget(cutterFrameHeightSpinBox, 0, 2, 1, 1);

        cutterGridLabel = new QLabel(framePanel);
        cutterGridLabel->setObjectName("cutterGridLabel");

        cutterLayout->addWidget(cutterGridLabel, 1, 0, 1, 1);

        cutterColumnsSpinBox = new QSpinBox(framePanel);
        cutterColumnsSpinBox->setObjectName("cutterColumnsSpinBox");
        cutterColumnsSpinBox->setMinimum(1);
        cutterColumnsSpinBox->setMaximum(10000);
        cutterColumnsSpinBox->setValue(1);

        cutterLayout->addWidget(cutterColumnsSpinBox, 1, 1, 1, 1);

        cutterRowsSpinBox = new QSpinBox(framePanel);
        cutterRowsSpinBox->setObjectName("cutterRowsSpinBox");
        cutterRowsSpinBox->setMinimum(1);
        cutterRowsSpinBox->setMaximum(10000);
        cutterRowsSpinBox->setValue(1);

        cutterLayout->addWidget(cutterRowsSpinBox, 1, 2, 1, 1);

        cutterModeLabel = new QLabel(framePanel);
        cutterModeLabel->setObjectName("cutterModeLabel");

        cutterLayout->addWidget(cutterModeLabel, 2, 0, 1, 1);

        cutterModeComboBox = new QComboBox(framePanel);
        cutterModeComboBox->addItem(QString());
        cutterModeComboBox->addItem(QString());
        cutterModeComboBox->addItem(QString());
        cutterModeComboBox->addItem(QString());
        cutterModeComboBox->addItem(QString());
        cutterModeComboBox->setObjectName("cutterModeComboBox");

        cutterLayout->addWidget(cutterModeComboBox, 2, 1, 1, 2);

        cutSpritesheetButton = new QPushButton(framePanel);
        cutSpritesheetButton->setObjectName("cutSpritesheetButton");

        cutterLayout->addWidget(cutSpritesheetButton, 3, 0, 1, 3);


        framePanelLayout->addLayout(cutterLayout);

        animationTimelineSlider = new QSlider(framePanel);
        animationTimelineSlider->setObjectName("animationTimelineSlider");
        animationTimelineSlider->setOrientation(Qt::Horizontal);
        animationTimelineSlider->setMinimum(0);
        animationTimelineSlider->setMaximum(0);

        framePanelLayout->addWidget(animationTimelineSlider);

        durationLayout = new QHBoxLayout();
        durationLayout->setObjectName("durationLayout");
        frameDurationLabel = new QLabel(framePanel);
        frameDurationLabel->setObjectName("frameDurationLabel");

        durationLayout->addWidget(frameDurationLabel);

        frameDurationSpinBox = new QDoubleSpinBox(framePanel);
        frameDurationSpinBox->setObjectName("frameDurationSpinBox");
        frameDurationSpinBox->setDecimals(3);
        frameDurationSpinBox->setMinimum(0.010000000000000);
        frameDurationSpinBox->setMaximum(60.000000000000000);
        frameDurationSpinBox->setSingleStep(0.010000000000000);

        durationLayout->addWidget(frameDurationSpinBox);


        framePanelLayout->addLayout(durationLayout);

        framePropertiesGroup = new QGroupBox(framePanel);
        framePropertiesGroup->setObjectName("framePropertiesGroup");
        framePropertiesLayout = new QFormLayout(framePropertiesGroup);
        framePropertiesLayout->setObjectName("framePropertiesLayout");
        frameNameLabel = new QLabel(framePropertiesGroup);
        frameNameLabel->setObjectName("frameNameLabel");

        framePropertiesLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, frameNameLabel);

        frameNameEdit = new QLineEdit(framePropertiesGroup);
        frameNameEdit->setObjectName("frameNameEdit");

        framePropertiesLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, frameNameEdit);

        frameRectXLabel = new QLabel(framePropertiesGroup);
        frameRectXLabel->setObjectName("frameRectXLabel");

        framePropertiesLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, frameRectXLabel);

        frameRectOriginLayout = new QHBoxLayout();
        frameRectOriginLayout->setObjectName("frameRectOriginLayout");
        frameXSpinBox = new QSpinBox(framePropertiesGroup);
        frameXSpinBox->setObjectName("frameXSpinBox");
        frameXSpinBox->setMaximum(1000000);

        frameRectOriginLayout->addWidget(frameXSpinBox);

        frameYSpinBox = new QSpinBox(framePropertiesGroup);
        frameYSpinBox->setObjectName("frameYSpinBox");
        frameYSpinBox->setMaximum(1000000);

        frameRectOriginLayout->addWidget(frameYSpinBox);


        framePropertiesLayout->setLayout(1, QFormLayout::ItemRole::FieldRole, frameRectOriginLayout);

        frameRectWidthLabel = new QLabel(framePropertiesGroup);
        frameRectWidthLabel->setObjectName("frameRectWidthLabel");

        framePropertiesLayout->setWidget(2, QFormLayout::ItemRole::LabelRole, frameRectWidthLabel);

        frameRectSizeLayout = new QHBoxLayout();
        frameRectSizeLayout->setObjectName("frameRectSizeLayout");
        frameWidthSpinBox = new QSpinBox(framePropertiesGroup);
        frameWidthSpinBox->setObjectName("frameWidthSpinBox");
        frameWidthSpinBox->setMinimum(1);
        frameWidthSpinBox->setMaximum(1000000);

        frameRectSizeLayout->addWidget(frameWidthSpinBox);

        frameHeightSpinBox = new QSpinBox(framePropertiesGroup);
        frameHeightSpinBox->setObjectName("frameHeightSpinBox");
        frameHeightSpinBox->setMinimum(1);
        frameHeightSpinBox->setMaximum(1000000);

        frameRectSizeLayout->addWidget(frameHeightSpinBox);


        framePropertiesLayout->setLayout(2, QFormLayout::ItemRole::FieldRole, frameRectSizeLayout);

        framePivotXLabel = new QLabel(framePropertiesGroup);
        framePivotXLabel->setObjectName("framePivotXLabel");

        framePropertiesLayout->setWidget(3, QFormLayout::ItemRole::LabelRole, framePivotXLabel);

        framePivotLayout = new QHBoxLayout();
        framePivotLayout->setObjectName("framePivotLayout");
        framePivotXSpinBox = new QDoubleSpinBox(framePropertiesGroup);
        framePivotXSpinBox->setObjectName("framePivotXSpinBox");
        framePivotXSpinBox->setDecimals(3);
        framePivotXSpinBox->setMinimum(-10.000000000000000);
        framePivotXSpinBox->setMaximum(10.000000000000000);
        framePivotXSpinBox->setSingleStep(0.050000000000000);

        framePivotLayout->addWidget(framePivotXSpinBox);

        framePivotYSpinBox = new QDoubleSpinBox(framePropertiesGroup);
        framePivotYSpinBox->setObjectName("framePivotYSpinBox");
        framePivotYSpinBox->setDecimals(3);
        framePivotYSpinBox->setMinimum(-10.000000000000000);
        framePivotYSpinBox->setMaximum(10.000000000000000);
        framePivotYSpinBox->setSingleStep(0.050000000000000);

        framePivotLayout->addWidget(framePivotYSpinBox);


        framePropertiesLayout->setLayout(3, QFormLayout::ItemRole::FieldRole, framePivotLayout);


        framePanelLayout->addWidget(framePropertiesGroup);

        animationSplitter->addWidget(framePanel);
        previewPanel = new QWidget(animationSplitter);
        previewPanel->setObjectName("previewPanel");
        previewPanelLayout = new QVBoxLayout(previewPanel);
        previewPanelLayout->setObjectName("previewPanelLayout");
        previewPanelLayout->setContentsMargins(0, 0, 0, 0);
        previewTitle = new QLabel(previewPanel);
        previewTitle->setObjectName("previewTitle");

        previewPanelLayout->addWidget(previewTitle);

        animationPlaybackLayout = new QHBoxLayout();
        animationPlaybackLayout->setObjectName("animationPlaybackLayout");
        playAnimationButton = new QPushButton(previewPanel);
        playAnimationButton->setObjectName("playAnimationButton");

        animationPlaybackLayout->addWidget(playAnimationButton);

        onionSkinCheckBox = new QCheckBox(previewPanel);
        onionSkinCheckBox->setObjectName("onionSkinCheckBox");

        animationPlaybackLayout->addWidget(onionSkinCheckBox);

        playbackSpacer = new QSpacerItem(24, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);

        animationPlaybackLayout->addItem(playbackSpacer);


        previewPanelLayout->addLayout(animationPlaybackLayout);

        animationViewportHost = new QWidget(previewPanel);
        animationViewportHost->setObjectName("animationViewportHost");

        previewPanelLayout->addWidget(animationViewportHost);

        animationStatusLabel = new QLabel(previewPanel);
        animationStatusLabel->setObjectName("animationStatusLabel");
        animationStatusLabel->setWordWrap(true);

        previewPanelLayout->addWidget(animationStatusLabel);

        animationSplitter->addWidget(previewPanel);

        animationLayout->addWidget(animationSplitter);


        retranslateUi(AnimationPage);

        QMetaObject::connectSlotsByName(AnimationPage);
    } // setupUi

    void retranslateUi(QWidget *AnimationPage)
    {
        emptyAnimationButton->setText(QCoreApplication::translate("AnimationPage", "Vide", nullptr));
        idlePresetButton->setText(QCoreApplication::translate("AnimationPage", "Preset Idle", nullptr));
        openAnimationButton->setText(QCoreApplication::translate("AnimationPage", "Ouvrir\342\200\246", nullptr));
        saveAnimationButton->setText(QCoreApplication::translate("AnimationPage", "Enregistrer", nullptr));
        saveAsAnimationButton->setText(QCoreApplication::translate("AnimationPage", "Enregistrer sous\342\200\246", nullptr));
        clipNameLabel->setText(QCoreApplication::translate("AnimationPage", "Nom du clip", nullptr));
        clipNameEdit->setPlaceholderText(QCoreApplication::translate("AnimationPage", "animation", nullptr));
        spriteSheetLabel->setText(QCoreApplication::translate("AnimationPage", "Aucune spritesheet", nullptr));
        framesTitle->setText(QCoreApplication::translate("AnimationPage", "Frames", nullptr));
        addFrameButton->setText(QCoreApplication::translate("AnimationPage", "Ajouter / dupliquer", nullptr));
        removeFrameButton->setText(QCoreApplication::translate("AnimationPage", "Supprimer", nullptr));
        cutterFrameSizeLabel->setText(QCoreApplication::translate("AnimationPage", "Frame L/H", nullptr));
        cutterGridLabel->setText(QCoreApplication::translate("AnimationPage", "Colonnes / lignes", nullptr));
        cutterModeLabel->setText(QCoreApplication::translate("AnimationPage", "Mode", nullptr));
        cutterModeComboBox->setItemText(0, QCoreApplication::translate("AnimationPage", "Grille", nullptr));
        cutterModeComboBox->setItemText(1, QCoreApplication::translate("AnimationPage", "Ligne par ligne", nullptr));
        cutterModeComboBox->setItemText(2, QCoreApplication::translate("AnimationPage", "Colonne par colonne", nullptr));
        cutterModeComboBox->setItemText(3, QCoreApplication::translate("AnimationPage", "Libre", nullptr));
        cutterModeComboBox->setItemText(4, QCoreApplication::translate("AnimationPage", "Composantes connexes", nullptr));

        cutSpritesheetButton->setText(QCoreApplication::translate("AnimationPage", "D\303\251couper la spritesheet", nullptr));
        frameDurationLabel->setText(QCoreApplication::translate("AnimationPage", "Dur\303\251e (s)", nullptr));
        framePropertiesGroup->setTitle(QCoreApplication::translate("AnimationPage", "Propri\303\251t\303\251s de la frame", nullptr));
        frameNameLabel->setText(QCoreApplication::translate("AnimationPage", "Nom", nullptr));
        frameRectXLabel->setText(QCoreApplication::translate("AnimationPage", "Source X / Y", nullptr));
        frameRectWidthLabel->setText(QCoreApplication::translate("AnimationPage", "Largeur / hauteur", nullptr));
        framePivotXLabel->setText(QCoreApplication::translate("AnimationPage", "Pivot X / Y", nullptr));
        previewTitle->setText(QCoreApplication::translate("AnimationPage", "Aper\303\247u \342\200\224 molette : zoom \302\267 clic droit : d\303\251placement \302\267 Home : recentrer", nullptr));
        playAnimationButton->setText(QCoreApplication::translate("AnimationPage", "Lire", nullptr));
        onionSkinCheckBox->setText(QCoreApplication::translate("AnimationPage", "Image pr\303\251c\303\251dente (ghost)", nullptr));
        animationStatusLabel->setText(QCoreApplication::translate("AnimationPage", "Ouvrez une animation ou cr\303\251ez-en une.", nullptr));
        (void)AnimationPage;
    } // retranslateUi

};

namespace Ui {
    class AnimationPage: public Ui_AnimationPage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_ANIMATIONPAGE_H
