/********************************************************************************
** Form generated from reading UI file 'AudioPage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_AUDIOPAGE_H
#define UI_AUDIOPAGE_H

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
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_AudioPage
{
public:
    QVBoxLayout *audioLayout;
    QLabel *audioTitle;
    QTabWidget *audioTabs;
    QWidget *audioPreviewTab;
    QVBoxLayout *audioPreviewLayout;
    QHBoxLayout *audioToolbar;
    QPushButton *openAudioButton;
    QPushButton *playAudioButton;
    QPushButton *stopAudioButton;
    QCheckBox *reverseAudioCheck;
    QLabel *audioFileLabel;
    QWidget *waveformHost;
    QLabel *audioStatusLabel;
    QSpacerItem *audioSpacer;
    QWidget *audioBankTab;
    QVBoxLayout *audioBankLayout;
    QHBoxLayout *audioBankToolbar;
    QPushButton *newAudioBankButton;
    QPushButton *openAudioBankButton;
    QPushButton *saveAudioBankButton;
    QPushButton *saveAsAudioBankButton;
    QPushButton *addAudioBankEntryButton;
    QPushButton *removeAudioBankEntryButton;
    QLabel *audioBankStatusLabel;
    QSplitter *audioBankSplitter;
    QListWidget *audioBankEntryList;
    QWidget *audioBankInspector;
    QVBoxLayout *audioBankInspectorLayout;
    QLabel *audioBankEntryTitle;
    QFormLayout *audioBankPropertiesLayout;
    QLabel *audioTrimStartLabel;
    QDoubleSpinBox *audioTrimStartSpinBox;
    QLabel *audioTrimEndLabel;
    QDoubleSpinBox *audioTrimEndSpinBox;
    QLabel *audioFadeInLabel;
    QDoubleSpinBox *audioFadeInSpinBox;
    QLabel *audioFadeOutLabel;
    QDoubleSpinBox *audioFadeOutSpinBox;
    QLabel *audioGainLabel;
    QDoubleSpinBox *audioGainSpinBox;
    QLabel *audioVolumeLabel;
    QDoubleSpinBox *audioVolumeSpinBox;
    QLabel *audioPitchLabel;
    QDoubleSpinBox *audioPitchSpinBox;
    QLabel *audioPanLabel;
    QDoubleSpinBox *audioPanSpinBox;
    QLabel *audioEffectLabel;
    QComboBox *audioEffectComboBox;
    QLabel *audioReverseLabel;
    QHBoxLayout *audioProcessingLayout;
    QCheckBox *audioReverseCheckBox;
    QCheckBox *audioNormalizeCheckBox;
    QCheckBox *audioBakePitchCheckBox;
    QCheckBox *audioBakeEffectCheckBox;
    QLabel *audioCategoryLabel;
    QComboBox *audioCategoryComboBox;
    QLabel *audioLoopLabel;
    QHBoxLayout *audioLoopSettings;
    QCheckBox *audioLoopCheckBox;
    QCheckBox *audioLoopPointsCheckBox;
    QLabel *audioLoopStartLabel;
    QHBoxLayout *audioLoopPoints;
    QDoubleSpinBox *audioLoopStartSpinBox;
    QDoubleSpinBox *audioLoopEndSpinBox;
    QLabel *audioEffectMixLabel;
    QDoubleSpinBox *audioEffectMixSpinBox;
    QHBoxLayout *audioBankActionsLayout;
    QPushButton *previewAudioBankEntryButton;
    QPushButton *exportAudioBankEntryButton;
    QPushButton *replaceAudioBankEntryButton;
    QLabel *audioExportStatusLabel;
    QGroupBox *audioSynthGroup;
    QGridLayout *audioSynthLayout;
    QLabel *audioSynthWaveLabel;
    QComboBox *audioSynthWaveComboBox;
    QLabel *audioSynthStartFrequencyLabel;
    QDoubleSpinBox *audioSynthStartFrequencySpinBox;
    QLabel *audioSynthEndFrequencyLabel;
    QDoubleSpinBox *audioSynthEndFrequencySpinBox;
    QLabel *audioSynthDurationLabel;
    QDoubleSpinBox *audioSynthDurationSpinBox;
    QLabel *audioSynthAmplitudeLabel;
    QDoubleSpinBox *audioSynthAmplitudeSpinBox;
    QDoubleSpinBox *audioSynthDecaySpinBox;
    QCheckBox *audioSynthAddToBankCheckBox;
    QPushButton *generateSynthAudioButton;

    void setupUi(QWidget *AudioPage)
    {
        if (AudioPage->objectName().isEmpty())
            AudioPage->setObjectName("AudioPage");
        audioLayout = new QVBoxLayout(AudioPage);
        audioLayout->setObjectName("audioLayout");
        audioLayout->setContentsMargins(16, 16, 16, 16);
        audioTitle = new QLabel(AudioPage);
        audioTitle->setObjectName("audioTitle");
        audioTitle->setStyleSheet(QString::fromUtf8("font-size: 22px; font-weight: 700;"));

        audioLayout->addWidget(audioTitle);

        audioTabs = new QTabWidget(AudioPage);
        audioTabs->setObjectName("audioTabs");
        audioPreviewTab = new QWidget();
        audioPreviewTab->setObjectName("audioPreviewTab");
        audioPreviewLayout = new QVBoxLayout(audioPreviewTab);
        audioPreviewLayout->setObjectName("audioPreviewLayout");
        audioToolbar = new QHBoxLayout();
        audioToolbar->setObjectName("audioToolbar");
        openAudioButton = new QPushButton(audioPreviewTab);
        openAudioButton->setObjectName("openAudioButton");

        audioToolbar->addWidget(openAudioButton);

        playAudioButton = new QPushButton(audioPreviewTab);
        playAudioButton->setObjectName("playAudioButton");

        audioToolbar->addWidget(playAudioButton);

        stopAudioButton = new QPushButton(audioPreviewTab);
        stopAudioButton->setObjectName("stopAudioButton");

        audioToolbar->addWidget(stopAudioButton);

        reverseAudioCheck = new QCheckBox(audioPreviewTab);
        reverseAudioCheck->setObjectName("reverseAudioCheck");

        audioToolbar->addWidget(reverseAudioCheck);


        audioPreviewLayout->addLayout(audioToolbar);

        audioFileLabel = new QLabel(audioPreviewTab);
        audioFileLabel->setObjectName("audioFileLabel");
        audioFileLabel->setWordWrap(true);

        audioPreviewLayout->addWidget(audioFileLabel);

        waveformHost = new QWidget(audioPreviewTab);
        waveformHost->setObjectName("waveformHost");

        audioPreviewLayout->addWidget(waveformHost);

        audioStatusLabel = new QLabel(audioPreviewTab);
        audioStatusLabel->setObjectName("audioStatusLabel");
        audioStatusLabel->setWordWrap(true);

        audioPreviewLayout->addWidget(audioStatusLabel);

        audioSpacer = new QSpacerItem(20, 40, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        audioPreviewLayout->addItem(audioSpacer);

        audioTabs->addTab(audioPreviewTab, QString());
        audioBankTab = new QWidget();
        audioBankTab->setObjectName("audioBankTab");
        audioBankLayout = new QVBoxLayout(audioBankTab);
        audioBankLayout->setObjectName("audioBankLayout");
        audioBankToolbar = new QHBoxLayout();
        audioBankToolbar->setObjectName("audioBankToolbar");
        newAudioBankButton = new QPushButton(audioBankTab);
        newAudioBankButton->setObjectName("newAudioBankButton");

        audioBankToolbar->addWidget(newAudioBankButton);

        openAudioBankButton = new QPushButton(audioBankTab);
        openAudioBankButton->setObjectName("openAudioBankButton");

        audioBankToolbar->addWidget(openAudioBankButton);

        saveAudioBankButton = new QPushButton(audioBankTab);
        saveAudioBankButton->setObjectName("saveAudioBankButton");

        audioBankToolbar->addWidget(saveAudioBankButton);

        saveAsAudioBankButton = new QPushButton(audioBankTab);
        saveAsAudioBankButton->setObjectName("saveAsAudioBankButton");

        audioBankToolbar->addWidget(saveAsAudioBankButton);

        addAudioBankEntryButton = new QPushButton(audioBankTab);
        addAudioBankEntryButton->setObjectName("addAudioBankEntryButton");

        audioBankToolbar->addWidget(addAudioBankEntryButton);

        removeAudioBankEntryButton = new QPushButton(audioBankTab);
        removeAudioBankEntryButton->setObjectName("removeAudioBankEntryButton");

        audioBankToolbar->addWidget(removeAudioBankEntryButton);


        audioBankLayout->addLayout(audioBankToolbar);

        audioBankStatusLabel = new QLabel(audioBankTab);
        audioBankStatusLabel->setObjectName("audioBankStatusLabel");
        audioBankStatusLabel->setWordWrap(true);

        audioBankLayout->addWidget(audioBankStatusLabel);

        audioBankSplitter = new QSplitter(audioBankTab);
        audioBankSplitter->setObjectName("audioBankSplitter");
        audioBankSplitter->setOrientation(Qt::Horizontal);
        audioBankEntryList = new QListWidget(audioBankSplitter);
        audioBankEntryList->setObjectName("audioBankEntryList");
        audioBankSplitter->addWidget(audioBankEntryList);
        audioBankInspector = new QWidget(audioBankSplitter);
        audioBankInspector->setObjectName("audioBankInspector");
        audioBankInspector->setMinimumSize(QSize(380, 0));
        audioBankInspectorLayout = new QVBoxLayout(audioBankInspector);
        audioBankInspectorLayout->setObjectName("audioBankInspectorLayout");
        audioBankInspectorLayout->setContentsMargins(0, 0, 0, 0);
        audioBankEntryTitle = new QLabel(audioBankInspector);
        audioBankEntryTitle->setObjectName("audioBankEntryTitle");
        audioBankEntryTitle->setStyleSheet(QString::fromUtf8("font-size: 18px; font-weight: 700;"));

        audioBankInspectorLayout->addWidget(audioBankEntryTitle);

        audioBankPropertiesLayout = new QFormLayout();
        audioBankPropertiesLayout->setObjectName("audioBankPropertiesLayout");
        audioTrimStartLabel = new QLabel(audioBankInspector);
        audioTrimStartLabel->setObjectName("audioTrimStartLabel");

        audioBankPropertiesLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, audioTrimStartLabel);

        audioTrimStartSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioTrimStartSpinBox->setObjectName("audioTrimStartSpinBox");
        audioTrimStartSpinBox->setDecimals(3);
        audioTrimStartSpinBox->setMaximum(100000.000000000000000);

        audioBankPropertiesLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, audioTrimStartSpinBox);

        audioTrimEndLabel = new QLabel(audioBankInspector);
        audioTrimEndLabel->setObjectName("audioTrimEndLabel");

        audioBankPropertiesLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, audioTrimEndLabel);

        audioTrimEndSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioTrimEndSpinBox->setObjectName("audioTrimEndSpinBox");
        audioTrimEndSpinBox->setDecimals(3);
        audioTrimEndSpinBox->setMaximum(100000.000000000000000);

        audioBankPropertiesLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, audioTrimEndSpinBox);

        audioFadeInLabel = new QLabel(audioBankInspector);
        audioFadeInLabel->setObjectName("audioFadeInLabel");

        audioBankPropertiesLayout->setWidget(2, QFormLayout::ItemRole::LabelRole, audioFadeInLabel);

        audioFadeInSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioFadeInSpinBox->setObjectName("audioFadeInSpinBox");
        audioFadeInSpinBox->setDecimals(3);
        audioFadeInSpinBox->setMaximum(100000.000000000000000);

        audioBankPropertiesLayout->setWidget(2, QFormLayout::ItemRole::FieldRole, audioFadeInSpinBox);

        audioFadeOutLabel = new QLabel(audioBankInspector);
        audioFadeOutLabel->setObjectName("audioFadeOutLabel");

        audioBankPropertiesLayout->setWidget(3, QFormLayout::ItemRole::LabelRole, audioFadeOutLabel);

        audioFadeOutSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioFadeOutSpinBox->setObjectName("audioFadeOutSpinBox");
        audioFadeOutSpinBox->setDecimals(3);
        audioFadeOutSpinBox->setMaximum(100000.000000000000000);

        audioBankPropertiesLayout->setWidget(3, QFormLayout::ItemRole::FieldRole, audioFadeOutSpinBox);

        audioGainLabel = new QLabel(audioBankInspector);
        audioGainLabel->setObjectName("audioGainLabel");

        audioBankPropertiesLayout->setWidget(4, QFormLayout::ItemRole::LabelRole, audioGainLabel);

        audioGainSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioGainSpinBox->setObjectName("audioGainSpinBox");
        audioGainSpinBox->setDecimals(2);
        audioGainSpinBox->setMinimum(0.050000000000000);
        audioGainSpinBox->setMaximum(4.000000000000000);
        audioGainSpinBox->setValue(1.000000000000000);

        audioBankPropertiesLayout->setWidget(4, QFormLayout::ItemRole::FieldRole, audioGainSpinBox);

        audioVolumeLabel = new QLabel(audioBankInspector);
        audioVolumeLabel->setObjectName("audioVolumeLabel");

        audioBankPropertiesLayout->setWidget(5, QFormLayout::ItemRole::LabelRole, audioVolumeLabel);

        audioVolumeSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioVolumeSpinBox->setObjectName("audioVolumeSpinBox");
        audioVolumeSpinBox->setDecimals(2);
        audioVolumeSpinBox->setMaximum(2.000000000000000);
        audioVolumeSpinBox->setValue(1.000000000000000);

        audioBankPropertiesLayout->setWidget(5, QFormLayout::ItemRole::FieldRole, audioVolumeSpinBox);

        audioPitchLabel = new QLabel(audioBankInspector);
        audioPitchLabel->setObjectName("audioPitchLabel");

        audioBankPropertiesLayout->setWidget(6, QFormLayout::ItemRole::LabelRole, audioPitchLabel);

        audioPitchSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioPitchSpinBox->setObjectName("audioPitchSpinBox");
        audioPitchSpinBox->setDecimals(2);
        audioPitchSpinBox->setMinimum(0.100000000000000);
        audioPitchSpinBox->setMaximum(4.000000000000000);
        audioPitchSpinBox->setValue(1.000000000000000);

        audioBankPropertiesLayout->setWidget(6, QFormLayout::ItemRole::FieldRole, audioPitchSpinBox);

        audioPanLabel = new QLabel(audioBankInspector);
        audioPanLabel->setObjectName("audioPanLabel");

        audioBankPropertiesLayout->setWidget(7, QFormLayout::ItemRole::LabelRole, audioPanLabel);

        audioPanSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioPanSpinBox->setObjectName("audioPanSpinBox");
        audioPanSpinBox->setDecimals(2);
        audioPanSpinBox->setMinimum(-1.000000000000000);
        audioPanSpinBox->setMaximum(1.000000000000000);

        audioBankPropertiesLayout->setWidget(7, QFormLayout::ItemRole::FieldRole, audioPanSpinBox);

        audioEffectLabel = new QLabel(audioBankInspector);
        audioEffectLabel->setObjectName("audioEffectLabel");

        audioBankPropertiesLayout->setWidget(8, QFormLayout::ItemRole::LabelRole, audioEffectLabel);

        audioEffectComboBox = new QComboBox(audioBankInspector);
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->addItem(QString());
        audioEffectComboBox->setObjectName("audioEffectComboBox");

        audioBankPropertiesLayout->setWidget(8, QFormLayout::ItemRole::FieldRole, audioEffectComboBox);

        audioReverseLabel = new QLabel(audioBankInspector);
        audioReverseLabel->setObjectName("audioReverseLabel");

        audioBankPropertiesLayout->setWidget(9, QFormLayout::ItemRole::LabelRole, audioReverseLabel);

        audioProcessingLayout = new QHBoxLayout();
        audioProcessingLayout->setObjectName("audioProcessingLayout");
        audioReverseCheckBox = new QCheckBox(audioBankInspector);
        audioReverseCheckBox->setObjectName("audioReverseCheckBox");

        audioProcessingLayout->addWidget(audioReverseCheckBox);

        audioNormalizeCheckBox = new QCheckBox(audioBankInspector);
        audioNormalizeCheckBox->setObjectName("audioNormalizeCheckBox");

        audioProcessingLayout->addWidget(audioNormalizeCheckBox);

        audioBakePitchCheckBox = new QCheckBox(audioBankInspector);
        audioBakePitchCheckBox->setObjectName("audioBakePitchCheckBox");
        audioBakePitchCheckBox->setChecked(true);

        audioProcessingLayout->addWidget(audioBakePitchCheckBox);

        audioBakeEffectCheckBox = new QCheckBox(audioBankInspector);
        audioBakeEffectCheckBox->setObjectName("audioBakeEffectCheckBox");
        audioBakeEffectCheckBox->setChecked(true);

        audioProcessingLayout->addWidget(audioBakeEffectCheckBox);


        audioBankPropertiesLayout->setLayout(9, QFormLayout::ItemRole::FieldRole, audioProcessingLayout);

        audioCategoryLabel = new QLabel(audioBankInspector);
        audioCategoryLabel->setObjectName("audioCategoryLabel");

        audioBankPropertiesLayout->setWidget(10, QFormLayout::ItemRole::LabelRole, audioCategoryLabel);

        audioCategoryComboBox = new QComboBox(audioBankInspector);
        audioCategoryComboBox->addItem(QString());
        audioCategoryComboBox->addItem(QString());
        audioCategoryComboBox->addItem(QString());
        audioCategoryComboBox->addItem(QString());
        audioCategoryComboBox->addItem(QString());
        audioCategoryComboBox->setObjectName("audioCategoryComboBox");

        audioBankPropertiesLayout->setWidget(10, QFormLayout::ItemRole::FieldRole, audioCategoryComboBox);

        audioLoopLabel = new QLabel(audioBankInspector);
        audioLoopLabel->setObjectName("audioLoopLabel");

        audioBankPropertiesLayout->setWidget(11, QFormLayout::ItemRole::LabelRole, audioLoopLabel);

        audioLoopSettings = new QHBoxLayout();
        audioLoopSettings->setObjectName("audioLoopSettings");
        audioLoopCheckBox = new QCheckBox(audioBankInspector);
        audioLoopCheckBox->setObjectName("audioLoopCheckBox");

        audioLoopSettings->addWidget(audioLoopCheckBox);

        audioLoopPointsCheckBox = new QCheckBox(audioBankInspector);
        audioLoopPointsCheckBox->setObjectName("audioLoopPointsCheckBox");

        audioLoopSettings->addWidget(audioLoopPointsCheckBox);


        audioBankPropertiesLayout->setLayout(11, QFormLayout::ItemRole::FieldRole, audioLoopSettings);

        audioLoopStartLabel = new QLabel(audioBankInspector);
        audioLoopStartLabel->setObjectName("audioLoopStartLabel");

        audioBankPropertiesLayout->setWidget(12, QFormLayout::ItemRole::LabelRole, audioLoopStartLabel);

        audioLoopPoints = new QHBoxLayout();
        audioLoopPoints->setObjectName("audioLoopPoints");
        audioLoopStartSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioLoopStartSpinBox->setObjectName("audioLoopStartSpinBox");
        audioLoopStartSpinBox->setDecimals(3);
        audioLoopStartSpinBox->setMaximum(100000.000000000000000);

        audioLoopPoints->addWidget(audioLoopStartSpinBox);

        audioLoopEndSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioLoopEndSpinBox->setObjectName("audioLoopEndSpinBox");
        audioLoopEndSpinBox->setDecimals(3);
        audioLoopEndSpinBox->setMaximum(100000.000000000000000);

        audioLoopPoints->addWidget(audioLoopEndSpinBox);


        audioBankPropertiesLayout->setLayout(12, QFormLayout::ItemRole::FieldRole, audioLoopPoints);

        audioEffectMixLabel = new QLabel(audioBankInspector);
        audioEffectMixLabel->setObjectName("audioEffectMixLabel");

        audioBankPropertiesLayout->setWidget(13, QFormLayout::ItemRole::LabelRole, audioEffectMixLabel);

        audioEffectMixSpinBox = new QDoubleSpinBox(audioBankInspector);
        audioEffectMixSpinBox->setObjectName("audioEffectMixSpinBox");
        audioEffectMixSpinBox->setDecimals(2);
        audioEffectMixSpinBox->setMaximum(1.000000000000000);
        audioEffectMixSpinBox->setValue(0.500000000000000);

        audioBankPropertiesLayout->setWidget(13, QFormLayout::ItemRole::FieldRole, audioEffectMixSpinBox);


        audioBankInspectorLayout->addLayout(audioBankPropertiesLayout);

        audioBankActionsLayout = new QHBoxLayout();
        audioBankActionsLayout->setObjectName("audioBankActionsLayout");
        previewAudioBankEntryButton = new QPushButton(audioBankInspector);
        previewAudioBankEntryButton->setObjectName("previewAudioBankEntryButton");

        audioBankActionsLayout->addWidget(previewAudioBankEntryButton);

        exportAudioBankEntryButton = new QPushButton(audioBankInspector);
        exportAudioBankEntryButton->setObjectName("exportAudioBankEntryButton");

        audioBankActionsLayout->addWidget(exportAudioBankEntryButton);

        replaceAudioBankEntryButton = new QPushButton(audioBankInspector);
        replaceAudioBankEntryButton->setObjectName("replaceAudioBankEntryButton");

        audioBankActionsLayout->addWidget(replaceAudioBankEntryButton);


        audioBankInspectorLayout->addLayout(audioBankActionsLayout);

        audioExportStatusLabel = new QLabel(audioBankInspector);
        audioExportStatusLabel->setObjectName("audioExportStatusLabel");
        audioExportStatusLabel->setWordWrap(true);

        audioBankInspectorLayout->addWidget(audioExportStatusLabel);

        audioBankSplitter->addWidget(audioBankInspector);

        audioBankLayout->addWidget(audioBankSplitter);

        audioSynthGroup = new QGroupBox(audioBankTab);
        audioSynthGroup->setObjectName("audioSynthGroup");
        audioSynthLayout = new QGridLayout(audioSynthGroup);
        audioSynthLayout->setObjectName("audioSynthLayout");
        audioSynthWaveLabel = new QLabel(audioSynthGroup);
        audioSynthWaveLabel->setObjectName("audioSynthWaveLabel");

        audioSynthLayout->addWidget(audioSynthWaveLabel, 0, 0, 1, 1);

        audioSynthWaveComboBox = new QComboBox(audioSynthGroup);
        audioSynthWaveComboBox->addItem(QString());
        audioSynthWaveComboBox->addItem(QString());
        audioSynthWaveComboBox->addItem(QString());
        audioSynthWaveComboBox->addItem(QString());
        audioSynthWaveComboBox->addItem(QString());
        audioSynthWaveComboBox->setObjectName("audioSynthWaveComboBox");

        audioSynthLayout->addWidget(audioSynthWaveComboBox, 0, 1, 1, 1);

        audioSynthStartFrequencyLabel = new QLabel(audioSynthGroup);
        audioSynthStartFrequencyLabel->setObjectName("audioSynthStartFrequencyLabel");

        audioSynthLayout->addWidget(audioSynthStartFrequencyLabel, 0, 2, 1, 1);

        audioSynthStartFrequencySpinBox = new QDoubleSpinBox(audioSynthGroup);
        audioSynthStartFrequencySpinBox->setObjectName("audioSynthStartFrequencySpinBox");
        audioSynthStartFrequencySpinBox->setMinimum(40.000000000000000);
        audioSynthStartFrequencySpinBox->setMaximum(3000.000000000000000);
        audioSynthStartFrequencySpinBox->setValue(440.000000000000000);

        audioSynthLayout->addWidget(audioSynthStartFrequencySpinBox, 0, 3, 1, 1);

        audioSynthEndFrequencyLabel = new QLabel(audioSynthGroup);
        audioSynthEndFrequencyLabel->setObjectName("audioSynthEndFrequencyLabel");

        audioSynthLayout->addWidget(audioSynthEndFrequencyLabel, 1, 0, 1, 1);

        audioSynthEndFrequencySpinBox = new QDoubleSpinBox(audioSynthGroup);
        audioSynthEndFrequencySpinBox->setObjectName("audioSynthEndFrequencySpinBox");
        audioSynthEndFrequencySpinBox->setMinimum(40.000000000000000);
        audioSynthEndFrequencySpinBox->setMaximum(3000.000000000000000);
        audioSynthEndFrequencySpinBox->setValue(220.000000000000000);

        audioSynthLayout->addWidget(audioSynthEndFrequencySpinBox, 1, 1, 1, 1);

        audioSynthDurationLabel = new QLabel(audioSynthGroup);
        audioSynthDurationLabel->setObjectName("audioSynthDurationLabel");

        audioSynthLayout->addWidget(audioSynthDurationLabel, 1, 2, 1, 1);

        audioSynthDurationSpinBox = new QDoubleSpinBox(audioSynthGroup);
        audioSynthDurationSpinBox->setObjectName("audioSynthDurationSpinBox");
        audioSynthDurationSpinBox->setMinimum(0.050000000000000);
        audioSynthDurationSpinBox->setMaximum(3.000000000000000);
        audioSynthDurationSpinBox->setValue(0.350000000000000);

        audioSynthLayout->addWidget(audioSynthDurationSpinBox, 1, 3, 1, 1);

        audioSynthAmplitudeLabel = new QLabel(audioSynthGroup);
        audioSynthAmplitudeLabel->setObjectName("audioSynthAmplitudeLabel");

        audioSynthLayout->addWidget(audioSynthAmplitudeLabel, 2, 0, 1, 1);

        audioSynthAmplitudeSpinBox = new QDoubleSpinBox(audioSynthGroup);
        audioSynthAmplitudeSpinBox->setObjectName("audioSynthAmplitudeSpinBox");
        audioSynthAmplitudeSpinBox->setMinimum(0.050000000000000);
        audioSynthAmplitudeSpinBox->setMaximum(1.000000000000000);
        audioSynthAmplitudeSpinBox->setValue(0.650000000000000);

        audioSynthLayout->addWidget(audioSynthAmplitudeSpinBox, 2, 1, 1, 1);

        audioSynthDecaySpinBox = new QDoubleSpinBox(audioSynthGroup);
        audioSynthDecaySpinBox->setObjectName("audioSynthDecaySpinBox");
        audioSynthDecaySpinBox->setMaximum(12.000000000000000);
        audioSynthDecaySpinBox->setValue(3.000000000000000);

        audioSynthLayout->addWidget(audioSynthDecaySpinBox, 2, 2, 1, 1);

        audioSynthAddToBankCheckBox = new QCheckBox(audioSynthGroup);
        audioSynthAddToBankCheckBox->setObjectName("audioSynthAddToBankCheckBox");
        audioSynthAddToBankCheckBox->setChecked(true);

        audioSynthLayout->addWidget(audioSynthAddToBankCheckBox, 2, 3, 1, 1);

        generateSynthAudioButton = new QPushButton(audioSynthGroup);
        generateSynthAudioButton->setObjectName("generateSynthAudioButton");

        audioSynthLayout->addWidget(generateSynthAudioButton, 3, 0, 1, 4);


        audioBankLayout->addWidget(audioSynthGroup);

        audioTabs->addTab(audioBankTab, QString());

        audioLayout->addWidget(audioTabs);


        retranslateUi(AudioPage);

        QMetaObject::connectSlotsByName(AudioPage);
    } // setupUi

    void retranslateUi(QWidget *AudioPage)
    {
        audioTitle->setText(QCoreApplication::translate("AudioPage", "Studio Audio \342\200\224 WinEngine AudioManager", nullptr));
        openAudioButton->setText(QCoreApplication::translate("AudioPage", "Ouvrir audio\342\200\246", nullptr));
        playAudioButton->setText(QCoreApplication::translate("AudioPage", "Lecture", nullptr));
        stopAudioButton->setText(QCoreApplication::translate("AudioPage", "Stop", nullptr));
        reverseAudioCheck->setText(QCoreApplication::translate("AudioPage", "Reverse (aper\303\247u invers\303\251)", nullptr));
        audioFileLabel->setText(QCoreApplication::translate("AudioPage", "Aucun fichier audio charg\303\251.", nullptr));
        audioStatusLabel->setText(QCoreApplication::translate("AudioPage", "Cliquez sur la forme d\342\200\231onde pour d\303\251placer la t\303\252te de lecture.", nullptr));
        audioTabs->setTabText(audioTabs->indexOf(audioPreviewTab), QCoreApplication::translate("AudioPage", "Aper\303\247u rapide", nullptr));
        newAudioBankButton->setText(QCoreApplication::translate("AudioPage", "Nouvelle banque", nullptr));
        openAudioBankButton->setText(QCoreApplication::translate("AudioPage", "Ouvrir banque\342\200\246", nullptr));
        saveAudioBankButton->setText(QCoreApplication::translate("AudioPage", "Enregistrer", nullptr));
        saveAsAudioBankButton->setText(QCoreApplication::translate("AudioPage", "Enregistrer sous\342\200\246", nullptr));
        addAudioBankEntryButton->setText(QCoreApplication::translate("AudioPage", "Ajouter audio\342\200\246", nullptr));
        removeAudioBankEntryButton->setText(QCoreApplication::translate("AudioPage", "Retirer", nullptr));
        audioBankStatusLabel->setText(QCoreApplication::translate("AudioPage", "Cr\303\251ez ou ouvrez une banque pour r\303\251f\303\251rencer et traiter des sons.", nullptr));
        audioBankEntryTitle->setText(QCoreApplication::translate("AudioPage", "S\303\251lectionnez une entr\303\251e", nullptr));
        audioTrimStartLabel->setText(QCoreApplication::translate("AudioPage", "Trim d\303\251but (s)", nullptr));
        audioTrimEndLabel->setText(QCoreApplication::translate("AudioPage", "Trim fin (s, 0=fin)", nullptr));
        audioFadeInLabel->setText(QCoreApplication::translate("AudioPage", "Fondu entrant (s)", nullptr));
        audioFadeOutLabel->setText(QCoreApplication::translate("AudioPage", "Fondu sortant (s)", nullptr));
        audioGainLabel->setText(QCoreApplication::translate("AudioPage", "Gain", nullptr));
        audioVolumeLabel->setText(QCoreApplication::translate("AudioPage", "Volume", nullptr));
        audioPitchLabel->setText(QCoreApplication::translate("AudioPage", "Pitch", nullptr));
        audioPanLabel->setText(QCoreApplication::translate("AudioPage", "Pan st\303\251r\303\251o", nullptr));
        audioEffectLabel->setText(QCoreApplication::translate("AudioPage", "Effet WinEngine", nullptr));
        audioEffectComboBox->setItemText(0, QCoreApplication::translate("AudioPage", "None", nullptr));
        audioEffectComboBox->setItemText(1, QCoreApplication::translate("AudioPage", "Lowpass", nullptr));
        audioEffectComboBox->setItemText(2, QCoreApplication::translate("AudioPage", "Highpass", nullptr));
        audioEffectComboBox->setItemText(3, QCoreApplication::translate("AudioPage", "Bandpass", nullptr));
        audioEffectComboBox->setItemText(4, QCoreApplication::translate("AudioPage", "Reverb", nullptr));
        audioEffectComboBox->setItemText(5, QCoreApplication::translate("AudioPage", "Delay", nullptr));
        audioEffectComboBox->setItemText(6, QCoreApplication::translate("AudioPage", "Echo", nullptr));
        audioEffectComboBox->setItemText(7, QCoreApplication::translate("AudioPage", "Flanger", nullptr));
        audioEffectComboBox->setItemText(8, QCoreApplication::translate("AudioPage", "Chorus", nullptr));
        audioEffectComboBox->setItemText(9, QCoreApplication::translate("AudioPage", "Underwater", nullptr));
        audioEffectComboBox->setItemText(10, QCoreApplication::translate("AudioPage", "Phone", nullptr));
        audioEffectComboBox->setItemText(11, QCoreApplication::translate("AudioPage", "Distortion", nullptr));
        audioEffectComboBox->setItemText(12, QCoreApplication::translate("AudioPage", "Tremolo", nullptr));
        audioEffectComboBox->setItemText(13, QCoreApplication::translate("AudioPage", "Bitcrusher", nullptr));
        audioEffectComboBox->setItemText(14, QCoreApplication::translate("AudioPage", "Robot", nullptr));
        audioEffectComboBox->setItemText(15, QCoreApplication::translate("AudioPage", "AutoWah", nullptr));
        audioEffectComboBox->setItemText(16, QCoreApplication::translate("AudioPage", "BassBoost", nullptr));

        audioReverseLabel->setText(QCoreApplication::translate("AudioPage", "Traitements export", nullptr));
        audioReverseCheckBox->setText(QCoreApplication::translate("AudioPage", "Reverse", nullptr));
        audioNormalizeCheckBox->setText(QCoreApplication::translate("AudioPage", "Normaliser", nullptr));
        audioBakePitchCheckBox->setText(QCoreApplication::translate("AudioPage", "Pitch cuit", nullptr));
        audioBakeEffectCheckBox->setText(QCoreApplication::translate("AudioPage", "Effet cuit", nullptr));
        audioCategoryLabel->setText(QCoreApplication::translate("AudioPage", "Cat\303\251gorie", nullptr));
        audioCategoryComboBox->setItemText(0, QCoreApplication::translate("AudioPage", "Music", nullptr));
        audioCategoryComboBox->setItemText(1, QCoreApplication::translate("AudioPage", "SFX", nullptr));
        audioCategoryComboBox->setItemText(2, QCoreApplication::translate("AudioPage", "Voice", nullptr));
        audioCategoryComboBox->setItemText(3, QCoreApplication::translate("AudioPage", "UI", nullptr));
        audioCategoryComboBox->setItemText(4, QCoreApplication::translate("AudioPage", "Ambient", nullptr));

        audioLoopLabel->setText(QCoreApplication::translate("AudioPage", "Lecture runtime", nullptr));
        audioLoopCheckBox->setText(QCoreApplication::translate("AudioPage", "Loop", nullptr));
        audioLoopPointsCheckBox->setText(QCoreApplication::translate("AudioPage", "Loop points", nullptr));
        audioLoopStartLabel->setText(QCoreApplication::translate("AudioPage", "Loop start / end (s)", nullptr));
        audioEffectMixLabel->setText(QCoreApplication::translate("AudioPage", "Effect mix", nullptr));
        previewAudioBankEntryButton->setText(QCoreApplication::translate("AudioPage", "\303\211couter", nullptr));
        exportAudioBankEntryButton->setText(QCoreApplication::translate("AudioPage", "Exporter trait\303\251\342\200\246", nullptr));
        replaceAudioBankEntryButton->setText(QCoreApplication::translate("AudioPage", "Appliquer et remplacer\342\200\246", nullptr));
        audioExportStatusLabel->setText(QCoreApplication::translate("AudioPage", "Les traitements sont appliqu\303\251s \303\240 l\342\200\231export WAV/OGG/FLAC, sans modifier la source.", nullptr));
        audioSynthGroup->setTitle(QCoreApplication::translate("AudioPage", "Generate a sound effect (WinTools synthesizer)", nullptr));
        audioSynthWaveLabel->setText(QCoreApplication::translate("AudioPage", "Wave", nullptr));
        audioSynthWaveComboBox->setItemText(0, QCoreApplication::translate("AudioPage", "Sine", nullptr));
        audioSynthWaveComboBox->setItemText(1, QCoreApplication::translate("AudioPage", "Square", nullptr));
        audioSynthWaveComboBox->setItemText(2, QCoreApplication::translate("AudioPage", "Triangle", nullptr));
        audioSynthWaveComboBox->setItemText(3, QCoreApplication::translate("AudioPage", "Saw", nullptr));
        audioSynthWaveComboBox->setItemText(4, QCoreApplication::translate("AudioPage", "Noise", nullptr));

        audioSynthStartFrequencyLabel->setText(QCoreApplication::translate("AudioPage", "Start Hz", nullptr));
        audioSynthEndFrequencyLabel->setText(QCoreApplication::translate("AudioPage", "End Hz", nullptr));
        audioSynthDurationLabel->setText(QCoreApplication::translate("AudioPage", "Duration (s)", nullptr));
        audioSynthAmplitudeLabel->setText(QCoreApplication::translate("AudioPage", "Amplitude / decay", nullptr));
        audioSynthAddToBankCheckBox->setText(QCoreApplication::translate("AudioPage", "Add to bank", nullptr));
        generateSynthAudioButton->setText(QCoreApplication::translate("AudioPage", "Generate and save WAV\342\200\246", nullptr));
        audioTabs->setTabText(audioTabs->indexOf(audioBankTab), QCoreApplication::translate("AudioPage", "Banque & traitement", nullptr));
        (void)AudioPage;
    } // retranslateUi

};

namespace Ui {
    class AudioPage: public Ui_AudioPage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_AUDIOPAGE_H
