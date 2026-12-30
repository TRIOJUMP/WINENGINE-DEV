/********************************************************************************
** Form generated from reading UI file 'ParticlePage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_PARTICLEPAGE_H
#define UI_PARTICLEPAGE_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_ParticlePage
{
public:
    QVBoxLayout *particleLayout;
    QHBoxLayout *particleToolbar;
    QComboBox *particlePresetComboBox;
    QPushButton *addParticlePresetButton;
    QPushButton *addParticleEmitterButton;
    QPushButton *openParticleConfigButton;
    QPushButton *saveParticleConfigButton;
    QHBoxLayout *particleActionsLayout;
    QPushButton *playParticleButton;
    QPushButton *burstParticleButton;
    QPushButton *stopParticleButton;
    QPushButton *removeParticleEmitterButton;
    QLabel *particleStatsLabel;
    QSplitter *particleSplitter;
    QWidget *particlePreviewHost;
    QWidget *particleInspector;
    QVBoxLayout *particleInspectorLayout;
    QListWidget *particleEmitterList;
    QLabel *particleEmitterTitle;
    QFormLayout *particlePropertiesLayout;
    QLabel *particleShapeLabel;
    QComboBox *particleShapeComboBox;
    QLabel *particleEmitterShapeLabel;
    QComboBox *particleEmitterShapeComboBox;
    QLabel *particleRateLabel;
    QDoubleSpinBox *particleRateSpinBox;
    QLabel *particleMaxLabel;
    QSpinBox *particleMaxSpinBox;
    QLabel *particleBurstLabel;
    QSpinBox *particleBurstSpinBox;
    QLabel *particleSizeStartLabel;
    QHBoxLayout *particleSizeLayout;
    QDoubleSpinBox *particleStartSizeSpinBox;
    QDoubleSpinBox *particleEndSizeSpinBox;
    QLabel *particleSizeRangeLabel;
    QHBoxLayout *particleSizeRangeLayout;
    QDoubleSpinBox *particleMinSizeSpinBox;
    QDoubleSpinBox *particleMaxSizeSpinBox;
    QCheckBox *particleSizeRandomCheckBox;
    QLabel *particleLifetimeLabel;
    QHBoxLayout *particleLifetimeLayout;
    QDoubleSpinBox *particleLifetimeMinSpinBox;
    QDoubleSpinBox *particleLifetimeMaxSpinBox;
    QLabel *particleSpeedLabel;
    QHBoxLayout *particleSpeedLayout;
    QDoubleSpinBox *particleSpeedMinSpinBox;
    QDoubleSpinBox *particleSpeedMaxSpinBox;
    QLabel *particleGravityLabel;
    QDoubleSpinBox *particleGravitySpinBox;
    QLabel *particleSpreadLabel;
    QDoubleSpinBox *particleSpreadSpinBox;
    QLabel *particleGlowLabel;
    QHBoxLayout *particleRenderLayout;
    QCheckBox *particleGlowCheckBox;
    QCheckBox *particleTrailCheckBox;
    QCheckBox *particleFadeCheckBox;
    QLabel *particleMotionLabel;
    QHBoxLayout *particleMotionLayout;
    QDoubleSpinBox *particleDragSpinBox;
    QDoubleSpinBox *particleTurbulenceSpinBox;
    QLabel *particleRotationLabel;
    QHBoxLayout *particleRotationLayout;
    QCheckBox *particleRotateCheckBox;
    QDoubleSpinBox *particleRotationMinSpinBox;
    QDoubleSpinBox *particleRotationMaxSpinBox;
    QLabel *particleDirectionOptionsLabel;
    QHBoxLayout *particleDirectionOptionsLayout;
    QCheckBox *particleRadialDirectionCheckBox;
    QCheckBox *particleAlignDirectionCheckBox;
    QLabel *particleColorsLabel;
    QHBoxLayout *particleColorsLayout;
    QPushButton *particleStartColorButton;
    QPushButton *particleEndColorButton;
    QCheckBox *particleColorRandomCheckBox;
    QLabel *particleEmitterGeometryLabel;
    QHBoxLayout *particleEmitterGeometryLayout;
    QDoubleSpinBox *particleEmitterRadiusSpinBox;
    QDoubleSpinBox *particleEmitterRingSpinBox;
    QLabel *particleEmitterSizeLabel;
    QHBoxLayout *particleEmitterSizeLayout;
    QDoubleSpinBox *particleEmitterWidthSpinBox;
    QDoubleSpinBox *particleEmitterHeightSpinBox;
    QDoubleSpinBox *particleEmitterConeSpinBox;
    QLabel *particleStatusLabel;

    void setupUi(QWidget *ParticlePage)
    {
        if (ParticlePage->objectName().isEmpty())
            ParticlePage->setObjectName("ParticlePage");
        particleLayout = new QVBoxLayout(ParticlePage);
        particleLayout->setObjectName("particleLayout");
        particleToolbar = new QHBoxLayout();
        particleToolbar->setObjectName("particleToolbar");
        particlePresetComboBox = new QComboBox(ParticlePage);
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->addItem(QString());
        particlePresetComboBox->setObjectName("particlePresetComboBox");

        particleToolbar->addWidget(particlePresetComboBox);

        addParticlePresetButton = new QPushButton(ParticlePage);
        addParticlePresetButton->setObjectName("addParticlePresetButton");

        particleToolbar->addWidget(addParticlePresetButton);

        addParticleEmitterButton = new QPushButton(ParticlePage);
        addParticleEmitterButton->setObjectName("addParticleEmitterButton");

        particleToolbar->addWidget(addParticleEmitterButton);

        openParticleConfigButton = new QPushButton(ParticlePage);
        openParticleConfigButton->setObjectName("openParticleConfigButton");

        particleToolbar->addWidget(openParticleConfigButton);

        saveParticleConfigButton = new QPushButton(ParticlePage);
        saveParticleConfigButton->setObjectName("saveParticleConfigButton");

        particleToolbar->addWidget(saveParticleConfigButton);


        particleLayout->addLayout(particleToolbar);

        particleActionsLayout = new QHBoxLayout();
        particleActionsLayout->setObjectName("particleActionsLayout");
        playParticleButton = new QPushButton(ParticlePage);
        playParticleButton->setObjectName("playParticleButton");

        particleActionsLayout->addWidget(playParticleButton);

        burstParticleButton = new QPushButton(ParticlePage);
        burstParticleButton->setObjectName("burstParticleButton");

        particleActionsLayout->addWidget(burstParticleButton);

        stopParticleButton = new QPushButton(ParticlePage);
        stopParticleButton->setObjectName("stopParticleButton");

        particleActionsLayout->addWidget(stopParticleButton);

        removeParticleEmitterButton = new QPushButton(ParticlePage);
        removeParticleEmitterButton->setObjectName("removeParticleEmitterButton");

        particleActionsLayout->addWidget(removeParticleEmitterButton);

        particleStatsLabel = new QLabel(ParticlePage);
        particleStatsLabel->setObjectName("particleStatsLabel");

        particleActionsLayout->addWidget(particleStatsLabel);


        particleLayout->addLayout(particleActionsLayout);

        particleSplitter = new QSplitter(ParticlePage);
        particleSplitter->setObjectName("particleSplitter");
        particleSplitter->setOrientation(Qt::Horizontal);
        particlePreviewHost = new QWidget(particleSplitter);
        particlePreviewHost->setObjectName("particlePreviewHost");
        particleSplitter->addWidget(particlePreviewHost);
        particleInspector = new QWidget(particleSplitter);
        particleInspector->setObjectName("particleInspector");
        particleInspector->setMinimumSize(QSize(330, 0));
        particleInspector->setMaximumSize(QSize(420, 16777215));
        particleInspectorLayout = new QVBoxLayout(particleInspector);
        particleInspectorLayout->setObjectName("particleInspectorLayout");
        particleInspectorLayout->setContentsMargins(0, 0, 0, 0);
        particleEmitterList = new QListWidget(particleInspector);
        particleEmitterList->setObjectName("particleEmitterList");

        particleInspectorLayout->addWidget(particleEmitterList);

        particleEmitterTitle = new QLabel(particleInspector);
        particleEmitterTitle->setObjectName("particleEmitterTitle");
        particleEmitterTitle->setStyleSheet(QString::fromUtf8("font-size: 18px; font-weight: 700;"));

        particleInspectorLayout->addWidget(particleEmitterTitle);

        particlePropertiesLayout = new QFormLayout();
        particlePropertiesLayout->setObjectName("particlePropertiesLayout");
        particleShapeLabel = new QLabel(particleInspector);
        particleShapeLabel->setObjectName("particleShapeLabel");

        particlePropertiesLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, particleShapeLabel);

        particleShapeComboBox = new QComboBox(particleInspector);
        particleShapeComboBox->addItem(QString());
        particleShapeComboBox->addItem(QString());
        particleShapeComboBox->addItem(QString());
        particleShapeComboBox->addItem(QString());
        particleShapeComboBox->addItem(QString());
        particleShapeComboBox->addItem(QString());
        particleShapeComboBox->addItem(QString());
        particleShapeComboBox->setObjectName("particleShapeComboBox");

        particlePropertiesLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, particleShapeComboBox);

        particleEmitterShapeLabel = new QLabel(particleInspector);
        particleEmitterShapeLabel->setObjectName("particleEmitterShapeLabel");

        particlePropertiesLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, particleEmitterShapeLabel);

        particleEmitterShapeComboBox = new QComboBox(particleInspector);
        particleEmitterShapeComboBox->addItem(QString());
        particleEmitterShapeComboBox->addItem(QString());
        particleEmitterShapeComboBox->addItem(QString());
        particleEmitterShapeComboBox->addItem(QString());
        particleEmitterShapeComboBox->addItem(QString());
        particleEmitterShapeComboBox->addItem(QString());
        particleEmitterShapeComboBox->addItem(QString());
        particleEmitterShapeComboBox->setObjectName("particleEmitterShapeComboBox");

        particlePropertiesLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, particleEmitterShapeComboBox);

        particleRateLabel = new QLabel(particleInspector);
        particleRateLabel->setObjectName("particleRateLabel");

        particlePropertiesLayout->setWidget(2, QFormLayout::ItemRole::LabelRole, particleRateLabel);

        particleRateSpinBox = new QDoubleSpinBox(particleInspector);
        particleRateSpinBox->setObjectName("particleRateSpinBox");
        particleRateSpinBox->setMaximum(10000.000000000000000);
        particleRateSpinBox->setValue(30.000000000000000);

        particlePropertiesLayout->setWidget(2, QFormLayout::ItemRole::FieldRole, particleRateSpinBox);

        particleMaxLabel = new QLabel(particleInspector);
        particleMaxLabel->setObjectName("particleMaxLabel");

        particlePropertiesLayout->setWidget(3, QFormLayout::ItemRole::LabelRole, particleMaxLabel);

        particleMaxSpinBox = new QSpinBox(particleInspector);
        particleMaxSpinBox->setObjectName("particleMaxSpinBox");
        particleMaxSpinBox->setMinimum(1);
        particleMaxSpinBox->setMaximum(100000);
        particleMaxSpinBox->setValue(200);

        particlePropertiesLayout->setWidget(3, QFormLayout::ItemRole::FieldRole, particleMaxSpinBox);

        particleBurstLabel = new QLabel(particleInspector);
        particleBurstLabel->setObjectName("particleBurstLabel");

        particlePropertiesLayout->setWidget(4, QFormLayout::ItemRole::LabelRole, particleBurstLabel);

        particleBurstSpinBox = new QSpinBox(particleInspector);
        particleBurstSpinBox->setObjectName("particleBurstSpinBox");
        particleBurstSpinBox->setMaximum(100000);

        particlePropertiesLayout->setWidget(4, QFormLayout::ItemRole::FieldRole, particleBurstSpinBox);

        particleSizeStartLabel = new QLabel(particleInspector);
        particleSizeStartLabel->setObjectName("particleSizeStartLabel");

        particlePropertiesLayout->setWidget(5, QFormLayout::ItemRole::LabelRole, particleSizeStartLabel);

        particleSizeLayout = new QHBoxLayout();
        particleSizeLayout->setObjectName("particleSizeLayout");
        particleStartSizeSpinBox = new QDoubleSpinBox(particleInspector);
        particleStartSizeSpinBox->setObjectName("particleStartSizeSpinBox");
        particleStartSizeSpinBox->setMaximum(1000.000000000000000);
        particleStartSizeSpinBox->setValue(5.000000000000000);

        particleSizeLayout->addWidget(particleStartSizeSpinBox);

        particleEndSizeSpinBox = new QDoubleSpinBox(particleInspector);
        particleEndSizeSpinBox->setObjectName("particleEndSizeSpinBox");
        particleEndSizeSpinBox->setMaximum(1000.000000000000000);

        particleSizeLayout->addWidget(particleEndSizeSpinBox);


        particlePropertiesLayout->setLayout(5, QFormLayout::ItemRole::FieldRole, particleSizeLayout);

        particleSizeRangeLabel = new QLabel(particleInspector);
        particleSizeRangeLabel->setObjectName("particleSizeRangeLabel");

        particlePropertiesLayout->setWidget(11, QFormLayout::ItemRole::LabelRole, particleSizeRangeLabel);

        particleSizeRangeLayout = new QHBoxLayout();
        particleSizeRangeLayout->setObjectName("particleSizeRangeLayout");
        particleMinSizeSpinBox = new QDoubleSpinBox(particleInspector);
        particleMinSizeSpinBox->setObjectName("particleMinSizeSpinBox");
        particleMinSizeSpinBox->setMaximum(1000.000000000000000);
        particleMinSizeSpinBox->setValue(2.000000000000000);

        particleSizeRangeLayout->addWidget(particleMinSizeSpinBox);

        particleMaxSizeSpinBox = new QDoubleSpinBox(particleInspector);
        particleMaxSizeSpinBox->setObjectName("particleMaxSizeSpinBox");
        particleMaxSizeSpinBox->setMaximum(1000.000000000000000);
        particleMaxSizeSpinBox->setValue(8.000000000000000);

        particleSizeRangeLayout->addWidget(particleMaxSizeSpinBox);

        particleSizeRandomCheckBox = new QCheckBox(particleInspector);
        particleSizeRandomCheckBox->setObjectName("particleSizeRandomCheckBox");

        particleSizeRangeLayout->addWidget(particleSizeRandomCheckBox);


        particlePropertiesLayout->setLayout(11, QFormLayout::ItemRole::FieldRole, particleSizeRangeLayout);

        particleLifetimeLabel = new QLabel(particleInspector);
        particleLifetimeLabel->setObjectName("particleLifetimeLabel");

        particlePropertiesLayout->setWidget(6, QFormLayout::ItemRole::LabelRole, particleLifetimeLabel);

        particleLifetimeLayout = new QHBoxLayout();
        particleLifetimeLayout->setObjectName("particleLifetimeLayout");
        particleLifetimeMinSpinBox = new QDoubleSpinBox(particleInspector);
        particleLifetimeMinSpinBox->setObjectName("particleLifetimeMinSpinBox");
        particleLifetimeMinSpinBox->setMinimum(0.010000000000000);
        particleLifetimeMinSpinBox->setMaximum(1000.000000000000000);
        particleLifetimeMinSpinBox->setValue(1.000000000000000);

        particleLifetimeLayout->addWidget(particleLifetimeMinSpinBox);

        particleLifetimeMaxSpinBox = new QDoubleSpinBox(particleInspector);
        particleLifetimeMaxSpinBox->setObjectName("particleLifetimeMaxSpinBox");
        particleLifetimeMaxSpinBox->setMinimum(0.010000000000000);
        particleLifetimeMaxSpinBox->setMaximum(1000.000000000000000);
        particleLifetimeMaxSpinBox->setValue(2.000000000000000);

        particleLifetimeLayout->addWidget(particleLifetimeMaxSpinBox);


        particlePropertiesLayout->setLayout(6, QFormLayout::ItemRole::FieldRole, particleLifetimeLayout);

        particleSpeedLabel = new QLabel(particleInspector);
        particleSpeedLabel->setObjectName("particleSpeedLabel");

        particlePropertiesLayout->setWidget(7, QFormLayout::ItemRole::LabelRole, particleSpeedLabel);

        particleSpeedLayout = new QHBoxLayout();
        particleSpeedLayout->setObjectName("particleSpeedLayout");
        particleSpeedMinSpinBox = new QDoubleSpinBox(particleInspector);
        particleSpeedMinSpinBox->setObjectName("particleSpeedMinSpinBox");
        particleSpeedMinSpinBox->setMaximum(10000.000000000000000);
        particleSpeedMinSpinBox->setValue(50.000000000000000);

        particleSpeedLayout->addWidget(particleSpeedMinSpinBox);

        particleSpeedMaxSpinBox = new QDoubleSpinBox(particleInspector);
        particleSpeedMaxSpinBox->setObjectName("particleSpeedMaxSpinBox");
        particleSpeedMaxSpinBox->setMaximum(10000.000000000000000);
        particleSpeedMaxSpinBox->setValue(150.000000000000000);

        particleSpeedLayout->addWidget(particleSpeedMaxSpinBox);


        particlePropertiesLayout->setLayout(7, QFormLayout::ItemRole::FieldRole, particleSpeedLayout);

        particleGravityLabel = new QLabel(particleInspector);
        particleGravityLabel->setObjectName("particleGravityLabel");

        particlePropertiesLayout->setWidget(8, QFormLayout::ItemRole::LabelRole, particleGravityLabel);

        particleGravitySpinBox = new QDoubleSpinBox(particleInspector);
        particleGravitySpinBox->setObjectName("particleGravitySpinBox");
        particleGravitySpinBox->setMinimum(-10000.000000000000000);
        particleGravitySpinBox->setMaximum(10000.000000000000000);
        particleGravitySpinBox->setValue(100.000000000000000);

        particlePropertiesLayout->setWidget(8, QFormLayout::ItemRole::FieldRole, particleGravitySpinBox);

        particleSpreadLabel = new QLabel(particleInspector);
        particleSpreadLabel->setObjectName("particleSpreadLabel");

        particlePropertiesLayout->setWidget(9, QFormLayout::ItemRole::LabelRole, particleSpreadLabel);

        particleSpreadSpinBox = new QDoubleSpinBox(particleInspector);
        particleSpreadSpinBox->setObjectName("particleSpreadSpinBox");
        particleSpreadSpinBox->setMaximum(360.000000000000000);
        particleSpreadSpinBox->setValue(45.000000000000000);

        particlePropertiesLayout->setWidget(9, QFormLayout::ItemRole::FieldRole, particleSpreadSpinBox);

        particleGlowLabel = new QLabel(particleInspector);
        particleGlowLabel->setObjectName("particleGlowLabel");

        particlePropertiesLayout->setWidget(10, QFormLayout::ItemRole::LabelRole, particleGlowLabel);

        particleRenderLayout = new QHBoxLayout();
        particleRenderLayout->setObjectName("particleRenderLayout");
        particleGlowCheckBox = new QCheckBox(particleInspector);
        particleGlowCheckBox->setObjectName("particleGlowCheckBox");

        particleRenderLayout->addWidget(particleGlowCheckBox);

        particleTrailCheckBox = new QCheckBox(particleInspector);
        particleTrailCheckBox->setObjectName("particleTrailCheckBox");

        particleRenderLayout->addWidget(particleTrailCheckBox);

        particleFadeCheckBox = new QCheckBox(particleInspector);
        particleFadeCheckBox->setObjectName("particleFadeCheckBox");
        particleFadeCheckBox->setChecked(true);

        particleRenderLayout->addWidget(particleFadeCheckBox);


        particlePropertiesLayout->setLayout(10, QFormLayout::ItemRole::FieldRole, particleRenderLayout);

        particleMotionLabel = new QLabel(particleInspector);
        particleMotionLabel->setObjectName("particleMotionLabel");

        particlePropertiesLayout->setWidget(12, QFormLayout::ItemRole::LabelRole, particleMotionLabel);

        particleMotionLayout = new QHBoxLayout();
        particleMotionLayout->setObjectName("particleMotionLayout");
        particleDragSpinBox = new QDoubleSpinBox(particleInspector);
        particleDragSpinBox->setObjectName("particleDragSpinBox");
        particleDragSpinBox->setMinimum(0.000000000000000);
        particleDragSpinBox->setMaximum(1.000000000000000);
        particleDragSpinBox->setSingleStep(0.010000000000000);
        particleDragSpinBox->setValue(0.980000000000000);

        particleMotionLayout->addWidget(particleDragSpinBox);

        particleTurbulenceSpinBox = new QDoubleSpinBox(particleInspector);
        particleTurbulenceSpinBox->setObjectName("particleTurbulenceSpinBox");
        particleTurbulenceSpinBox->setMinimum(0.000000000000000);
        particleTurbulenceSpinBox->setMaximum(10000.000000000000000);

        particleMotionLayout->addWidget(particleTurbulenceSpinBox);


        particlePropertiesLayout->setLayout(12, QFormLayout::ItemRole::FieldRole, particleMotionLayout);

        particleRotationLabel = new QLabel(particleInspector);
        particleRotationLabel->setObjectName("particleRotationLabel");

        particlePropertiesLayout->setWidget(13, QFormLayout::ItemRole::LabelRole, particleRotationLabel);

        particleRotationLayout = new QHBoxLayout();
        particleRotationLayout->setObjectName("particleRotationLayout");
        particleRotateCheckBox = new QCheckBox(particleInspector);
        particleRotateCheckBox->setObjectName("particleRotateCheckBox");

        particleRotationLayout->addWidget(particleRotateCheckBox);

        particleRotationMinSpinBox = new QDoubleSpinBox(particleInspector);
        particleRotationMinSpinBox->setObjectName("particleRotationMinSpinBox");
        particleRotationMinSpinBox->setMinimum(-10000.000000000000000);
        particleRotationMinSpinBox->setMaximum(10000.000000000000000);
        particleRotationMinSpinBox->setValue(-90.000000000000000);

        particleRotationLayout->addWidget(particleRotationMinSpinBox);

        particleRotationMaxSpinBox = new QDoubleSpinBox(particleInspector);
        particleRotationMaxSpinBox->setObjectName("particleRotationMaxSpinBox");
        particleRotationMaxSpinBox->setMinimum(-10000.000000000000000);
        particleRotationMaxSpinBox->setMaximum(10000.000000000000000);
        particleRotationMaxSpinBox->setValue(90.000000000000000);

        particleRotationLayout->addWidget(particleRotationMaxSpinBox);


        particlePropertiesLayout->setLayout(13, QFormLayout::ItemRole::FieldRole, particleRotationLayout);

        particleDirectionOptionsLabel = new QLabel(particleInspector);
        particleDirectionOptionsLabel->setObjectName("particleDirectionOptionsLabel");

        particlePropertiesLayout->setWidget(14, QFormLayout::ItemRole::LabelRole, particleDirectionOptionsLabel);

        particleDirectionOptionsLayout = new QHBoxLayout();
        particleDirectionOptionsLayout->setObjectName("particleDirectionOptionsLayout");
        particleRadialDirectionCheckBox = new QCheckBox(particleInspector);
        particleRadialDirectionCheckBox->setObjectName("particleRadialDirectionCheckBox");

        particleDirectionOptionsLayout->addWidget(particleRadialDirectionCheckBox);

        particleAlignDirectionCheckBox = new QCheckBox(particleInspector);
        particleAlignDirectionCheckBox->setObjectName("particleAlignDirectionCheckBox");

        particleDirectionOptionsLayout->addWidget(particleAlignDirectionCheckBox);


        particlePropertiesLayout->setLayout(14, QFormLayout::ItemRole::FieldRole, particleDirectionOptionsLayout);

        particleColorsLabel = new QLabel(particleInspector);
        particleColorsLabel->setObjectName("particleColorsLabel");

        particlePropertiesLayout->setWidget(15, QFormLayout::ItemRole::LabelRole, particleColorsLabel);

        particleColorsLayout = new QHBoxLayout();
        particleColorsLayout->setObjectName("particleColorsLayout");
        particleStartColorButton = new QPushButton(particleInspector);
        particleStartColorButton->setObjectName("particleStartColorButton");

        particleColorsLayout->addWidget(particleStartColorButton);

        particleEndColorButton = new QPushButton(particleInspector);
        particleEndColorButton->setObjectName("particleEndColorButton");

        particleColorsLayout->addWidget(particleEndColorButton);

        particleColorRandomCheckBox = new QCheckBox(particleInspector);
        particleColorRandomCheckBox->setObjectName("particleColorRandomCheckBox");

        particleColorsLayout->addWidget(particleColorRandomCheckBox);


        particlePropertiesLayout->setLayout(15, QFormLayout::ItemRole::FieldRole, particleColorsLayout);

        particleEmitterGeometryLabel = new QLabel(particleInspector);
        particleEmitterGeometryLabel->setObjectName("particleEmitterGeometryLabel");

        particlePropertiesLayout->setWidget(16, QFormLayout::ItemRole::LabelRole, particleEmitterGeometryLabel);

        particleEmitterGeometryLayout = new QHBoxLayout();
        particleEmitterGeometryLayout->setObjectName("particleEmitterGeometryLayout");
        particleEmitterRadiusSpinBox = new QDoubleSpinBox(particleInspector);
        particleEmitterRadiusSpinBox->setObjectName("particleEmitterRadiusSpinBox");
        particleEmitterRadiusSpinBox->setMaximum(10000.000000000000000);
        particleEmitterRadiusSpinBox->setValue(50.000000000000000);

        particleEmitterGeometryLayout->addWidget(particleEmitterRadiusSpinBox);

        particleEmitterRingSpinBox = new QDoubleSpinBox(particleInspector);
        particleEmitterRingSpinBox->setObjectName("particleEmitterRingSpinBox");
        particleEmitterRingSpinBox->setMaximum(10000.000000000000000);
        particleEmitterRingSpinBox->setValue(10.000000000000000);

        particleEmitterGeometryLayout->addWidget(particleEmitterRingSpinBox);


        particlePropertiesLayout->setLayout(16, QFormLayout::ItemRole::FieldRole, particleEmitterGeometryLayout);

        particleEmitterSizeLabel = new QLabel(particleInspector);
        particleEmitterSizeLabel->setObjectName("particleEmitterSizeLabel");

        particlePropertiesLayout->setWidget(17, QFormLayout::ItemRole::LabelRole, particleEmitterSizeLabel);

        particleEmitterSizeLayout = new QHBoxLayout();
        particleEmitterSizeLayout->setObjectName("particleEmitterSizeLayout");
        particleEmitterWidthSpinBox = new QDoubleSpinBox(particleInspector);
        particleEmitterWidthSpinBox->setObjectName("particleEmitterWidthSpinBox");
        particleEmitterWidthSpinBox->setMaximum(10000.000000000000000);
        particleEmitterWidthSpinBox->setValue(100.000000000000000);

        particleEmitterSizeLayout->addWidget(particleEmitterWidthSpinBox);

        particleEmitterHeightSpinBox = new QDoubleSpinBox(particleInspector);
        particleEmitterHeightSpinBox->setObjectName("particleEmitterHeightSpinBox");
        particleEmitterHeightSpinBox->setMaximum(10000.000000000000000);
        particleEmitterHeightSpinBox->setValue(100.000000000000000);

        particleEmitterSizeLayout->addWidget(particleEmitterHeightSpinBox);

        particleEmitterConeSpinBox = new QDoubleSpinBox(particleInspector);
        particleEmitterConeSpinBox->setObjectName("particleEmitterConeSpinBox");
        particleEmitterConeSpinBox->setMaximum(360.000000000000000);
        particleEmitterConeSpinBox->setValue(90.000000000000000);

        particleEmitterSizeLayout->addWidget(particleEmitterConeSpinBox);


        particlePropertiesLayout->setLayout(17, QFormLayout::ItemRole::FieldRole, particleEmitterSizeLayout);


        particleInspectorLayout->addLayout(particlePropertiesLayout);

        particleStatusLabel = new QLabel(particleInspector);
        particleStatusLabel->setObjectName("particleStatusLabel");
        particleStatusLabel->setWordWrap(true);

        particleInspectorLayout->addWidget(particleStatusLabel);

        particleSplitter->addWidget(particleInspector);

        particleLayout->addWidget(particleSplitter);


        retranslateUi(ParticlePage);

        QMetaObject::connectSlotsByName(ParticlePage);
    } // setupUi

    void retranslateUi(QWidget *ParticlePage)
    {
        particlePresetComboBox->setItemText(0, QCoreApplication::translate("ParticlePage", "Fire", nullptr));
        particlePresetComboBox->setItemText(1, QCoreApplication::translate("ParticlePage", "Smoke", nullptr));
        particlePresetComboBox->setItemText(2, QCoreApplication::translate("ParticlePage", "Explosion", nullptr));
        particlePresetComboBox->setItemText(3, QCoreApplication::translate("ParticlePage", "Spark", nullptr));
        particlePresetComboBox->setItemText(4, QCoreApplication::translate("ParticlePage", "Magic", nullptr));
        particlePresetComboBox->setItemText(5, QCoreApplication::translate("ParticlePage", "Blood", nullptr));
        particlePresetComboBox->setItemText(6, QCoreApplication::translate("ParticlePage", "Bubble", nullptr));
        particlePresetComboBox->setItemText(7, QCoreApplication::translate("ParticlePage", "Stars", nullptr));
        particlePresetComboBox->setItemText(8, QCoreApplication::translate("ParticlePage", "Rain", nullptr));
        particlePresetComboBox->setItemText(9, QCoreApplication::translate("ParticlePage", "Snow", nullptr));
        particlePresetComboBox->setItemText(10, QCoreApplication::translate("ParticlePage", "Confetti", nullptr));
        particlePresetComboBox->setItemText(11, QCoreApplication::translate("ParticlePage", "Hearts", nullptr));
        particlePresetComboBox->setItemText(12, QCoreApplication::translate("ParticlePage", "Portal", nullptr));
        particlePresetComboBox->setItemText(13, QCoreApplication::translate("ParticlePage", "Electric", nullptr));

        addParticlePresetButton->setText(QCoreApplication::translate("ParticlePage", "Ajouter preset", nullptr));
        addParticleEmitterButton->setText(QCoreApplication::translate("ParticlePage", "\303\211metteur vide", nullptr));
        openParticleConfigButton->setText(QCoreApplication::translate("ParticlePage", "Ouvrir JSON/INI\342\200\246", nullptr));
        saveParticleConfigButton->setText(QCoreApplication::translate("ParticlePage", "Enregistrer config\342\200\246", nullptr));
        playParticleButton->setText(QCoreApplication::translate("ParticlePage", "Lire", nullptr));
        burstParticleButton->setText(QCoreApplication::translate("ParticlePage", "Burst", nullptr));
        stopParticleButton->setText(QCoreApplication::translate("ParticlePage", "Stop / vider", nullptr));
        removeParticleEmitterButton->setText(QCoreApplication::translate("ParticlePage", "Supprimer \303\251metteur", nullptr));
        particleStatsLabel->setText(QCoreApplication::translate("ParticlePage", "0 \303\251metteur \302\267 0 particule", nullptr));
        particleEmitterTitle->setText(QCoreApplication::translate("ParticlePage", "\303\211metteur", nullptr));
        particleShapeLabel->setText(QCoreApplication::translate("ParticlePage", "Forme particule", nullptr));
        particleShapeComboBox->setItemText(0, QCoreApplication::translate("ParticlePage", "Cercle", nullptr));
        particleShapeComboBox->setItemText(1, QCoreApplication::translate("ParticlePage", "Rectangle", nullptr));
        particleShapeComboBox->setItemText(2, QCoreApplication::translate("ParticlePage", "Ligne", nullptr));
        particleShapeComboBox->setItemText(3, QCoreApplication::translate("ParticlePage", "Triangle", nullptr));
        particleShapeComboBox->setItemText(4, QCoreApplication::translate("ParticlePage", "\303\211toile", nullptr));
        particleShapeComboBox->setItemText(5, QCoreApplication::translate("ParticlePage", "Sprite", nullptr));
        particleShapeComboBox->setItemText(6, QCoreApplication::translate("ParticlePage", "C\305\223ur", nullptr));

        particleEmitterShapeLabel->setText(QCoreApplication::translate("ParticlePage", "Forme \303\251metteur", nullptr));
        particleEmitterShapeComboBox->setItemText(0, QCoreApplication::translate("ParticlePage", "Point", nullptr));
        particleEmitterShapeComboBox->setItemText(1, QCoreApplication::translate("ParticlePage", "Cercle", nullptr));
        particleEmitterShapeComboBox->setItemText(2, QCoreApplication::translate("ParticlePage", "Rectangle", nullptr));
        particleEmitterShapeComboBox->setItemText(3, QCoreApplication::translate("ParticlePage", "Ligne", nullptr));
        particleEmitterShapeComboBox->setItemText(4, QCoreApplication::translate("ParticlePage", "Anneau", nullptr));
        particleEmitterShapeComboBox->setItemText(5, QCoreApplication::translate("ParticlePage", "C\303\264ne", nullptr));
        particleEmitterShapeComboBox->setItemText(6, QCoreApplication::translate("ParticlePage", "Burst", nullptr));

        particleRateLabel->setText(QCoreApplication::translate("ParticlePage", "\303\211mission (part/s)", nullptr));
        particleMaxLabel->setText(QCoreApplication::translate("ParticlePage", "Max particules", nullptr));
        particleBurstLabel->setText(QCoreApplication::translate("ParticlePage", "Nombre burst", nullptr));
        particleSizeStartLabel->setText(QCoreApplication::translate("ParticlePage", "Taille d\303\251but / fin", nullptr));
        particleSizeRangeLabel->setText(QCoreApplication::translate("ParticlePage", "Taille al\303\251atoire min/max", nullptr));
        particleSizeRandomCheckBox->setText(QCoreApplication::translate("ParticlePage", "Al\303\251atoire", nullptr));
        particleLifetimeLabel->setText(QCoreApplication::translate("ParticlePage", "Dur\303\251e de vie min/max", nullptr));
        particleSpeedLabel->setText(QCoreApplication::translate("ParticlePage", "Vitesse min/max", nullptr));
        particleGravityLabel->setText(QCoreApplication::translate("ParticlePage", "Gravit\303\251", nullptr));
        particleSpreadLabel->setText(QCoreApplication::translate("ParticlePage", "\303\211talement (\302\260)", nullptr));
        particleGlowLabel->setText(QCoreApplication::translate("ParticlePage", "Rendu", nullptr));
        particleGlowCheckBox->setText(QCoreApplication::translate("ParticlePage", "Glow", nullptr));
        particleTrailCheckBox->setText(QCoreApplication::translate("ParticlePage", "Tra\303\256n\303\251e", nullptr));
        particleFadeCheckBox->setText(QCoreApplication::translate("ParticlePage", "Fade", nullptr));
        particleMotionLabel->setText(QCoreApplication::translate("ParticlePage", "Drag / turbulence", nullptr));
        particleRotationLabel->setText(QCoreApplication::translate("ParticlePage", "Rotation min/max (\302\260/s)", nullptr));
        particleRotateCheckBox->setText(QCoreApplication::translate("ParticlePage", "Activer", nullptr));
        particleDirectionOptionsLabel->setText(QCoreApplication::translate("ParticlePage", "Direction", nullptr));
        particleRadialDirectionCheckBox->setText(QCoreApplication::translate("ParticlePage", "Radiale", nullptr));
        particleAlignDirectionCheckBox->setText(QCoreApplication::translate("ParticlePage", "Aligner forme", nullptr));
        particleColorsLabel->setText(QCoreApplication::translate("ParticlePage", "Couleurs d\303\251but / fin", nullptr));
        particleStartColorButton->setText(QCoreApplication::translate("ParticlePage", "D\303\251but", nullptr));
        particleEndColorButton->setText(QCoreApplication::translate("ParticlePage", "Fin", nullptr));
        particleColorRandomCheckBox->setText(QCoreApplication::translate("ParticlePage", "Al\303\251atoire", nullptr));
        particleEmitterGeometryLabel->setText(QCoreApplication::translate("ParticlePage", "Rayon / anneau", nullptr));
        particleEmitterSizeLabel->setText(QCoreApplication::translate("ParticlePage", "\303\211metteur L / H / c\303\264ne", nullptr));
        particleStatusLabel->setText(QCoreApplication::translate("ParticlePage", "Les modifications sont appliqu\303\251es \303\240 ParticleSystem.", nullptr));
        (void)ParticlePage;
    } // retranslateUi

};

namespace Ui {
    class ParticlePage: public Ui_ParticlePage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_PARTICLEPAGE_H
