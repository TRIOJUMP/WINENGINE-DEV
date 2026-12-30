/********************************************************************************
** Form generated from reading UI file 'DataStudioPage.ui'
**
** Created by: Qt User Interface Compiler version 6.12.1
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_DATASTUDIOPAGE_H
#define UI_DATASTUDIOPAGE_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFormLayout>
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

class Ui_DataStudioPage
{
public:
    QVBoxLayout *dataStudioLayout;
    QHBoxLayout *dataToolbar;
    QPushButton *newDataDocumentButton;
    QPushButton *openDataDocumentButton;
    QPushButton *saveDataDocumentButton;
    QPushButton *saveAsDataDocumentButton;
    QLabel *dataDocumentStatusLabel;
    QFormLayout *dataDocumentPropertiesLayout;
    QLabel *dataDocumentNameLabel;
    QLineEdit *dataDocumentNameEdit;
    QSplitter *dataStudioSplitter;
    QWidget *customPackListPane;
    QVBoxLayout *customPackListLayout;
    QLabel *customPackListTitle;
    QListWidget *customPackList;
    QHBoxLayout *customPackActionsLayout;
    QPushButton *addCustomPackButton;
    QPushButton *removeCustomPackButton;
    QWidget *customPackInspector;
    QVBoxLayout *customPackInspectorLayout;
    QFormLayout *customPackPropertiesLayout;
    QLabel *customPackIdLabel;
    QLineEdit *customPackIdEdit;
    QLabel *customPackCategoryLabel;
    QLineEdit *customPackCategoryEdit;
    QTabWidget *customPackValuesTabs;
    QWidget *stringValuesTab;
    QVBoxLayout *stringValuesLayout;
    QTableWidget *stringValuesTable;
    QHBoxLayout *stringActionsLayout;
    QPushButton *addStringValueButton;
    QPushButton *removeStringValueButton;
    QWidget *floatValuesTab;
    QVBoxLayout *floatValuesLayout;
    QTableWidget *floatValuesTable;
    QHBoxLayout *floatActionsLayout;
    QPushButton *addFloatValueButton;
    QPushButton *removeFloatValueButton;
    QWidget *intValuesTab;
    QVBoxLayout *intValuesLayout;
    QTableWidget *intValuesTable;
    QHBoxLayout *intActionsLayout;
    QPushButton *addIntValueButton;
    QPushButton *removeIntValueButton;
    QLabel *customPackHelpLabel;

    void setupUi(QWidget *DataStudioPage)
    {
        if (DataStudioPage->objectName().isEmpty())
            DataStudioPage->setObjectName("DataStudioPage");
        dataStudioLayout = new QVBoxLayout(DataStudioPage);
        dataStudioLayout->setObjectName("dataStudioLayout");
        dataToolbar = new QHBoxLayout();
        dataToolbar->setObjectName("dataToolbar");
        newDataDocumentButton = new QPushButton(DataStudioPage);
        newDataDocumentButton->setObjectName("newDataDocumentButton");

        dataToolbar->addWidget(newDataDocumentButton);

        openDataDocumentButton = new QPushButton(DataStudioPage);
        openDataDocumentButton->setObjectName("openDataDocumentButton");

        dataToolbar->addWidget(openDataDocumentButton);

        saveDataDocumentButton = new QPushButton(DataStudioPage);
        saveDataDocumentButton->setObjectName("saveDataDocumentButton");

        dataToolbar->addWidget(saveDataDocumentButton);

        saveAsDataDocumentButton = new QPushButton(DataStudioPage);
        saveAsDataDocumentButton->setObjectName("saveAsDataDocumentButton");

        dataToolbar->addWidget(saveAsDataDocumentButton);

        dataDocumentStatusLabel = new QLabel(DataStudioPage);
        dataDocumentStatusLabel->setObjectName("dataDocumentStatusLabel");

        dataToolbar->addWidget(dataDocumentStatusLabel);


        dataStudioLayout->addLayout(dataToolbar);

        dataDocumentPropertiesLayout = new QFormLayout();
        dataDocumentPropertiesLayout->setObjectName("dataDocumentPropertiesLayout");
        dataDocumentNameLabel = new QLabel(DataStudioPage);
        dataDocumentNameLabel->setObjectName("dataDocumentNameLabel");

        dataDocumentPropertiesLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, dataDocumentNameLabel);

        dataDocumentNameEdit = new QLineEdit(DataStudioPage);
        dataDocumentNameEdit->setObjectName("dataDocumentNameEdit");

        dataDocumentPropertiesLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, dataDocumentNameEdit);


        dataStudioLayout->addLayout(dataDocumentPropertiesLayout);

        dataStudioSplitter = new QSplitter(DataStudioPage);
        dataStudioSplitter->setObjectName("dataStudioSplitter");
        dataStudioSplitter->setOrientation(Qt::Horizontal);
        customPackListPane = new QWidget(dataStudioSplitter);
        customPackListPane->setObjectName("customPackListPane");
        customPackListLayout = new QVBoxLayout(customPackListPane);
        customPackListLayout->setObjectName("customPackListLayout");
        customPackListTitle = new QLabel(customPackListPane);
        customPackListTitle->setObjectName("customPackListTitle");
        customPackListTitle->setStyleSheet(QString::fromUtf8("font-size: 17px; font-weight: 700;"));

        customPackListLayout->addWidget(customPackListTitle);

        customPackList = new QListWidget(customPackListPane);
        customPackList->setObjectName("customPackList");

        customPackListLayout->addWidget(customPackList);

        customPackActionsLayout = new QHBoxLayout();
        customPackActionsLayout->setObjectName("customPackActionsLayout");
        addCustomPackButton = new QPushButton(customPackListPane);
        addCustomPackButton->setObjectName("addCustomPackButton");

        customPackActionsLayout->addWidget(addCustomPackButton);

        removeCustomPackButton = new QPushButton(customPackListPane);
        removeCustomPackButton->setObjectName("removeCustomPackButton");

        customPackActionsLayout->addWidget(removeCustomPackButton);


        customPackListLayout->addLayout(customPackActionsLayout);

        dataStudioSplitter->addWidget(customPackListPane);
        customPackInspector = new QWidget(dataStudioSplitter);
        customPackInspector->setObjectName("customPackInspector");
        customPackInspectorLayout = new QVBoxLayout(customPackInspector);
        customPackInspectorLayout->setObjectName("customPackInspectorLayout");
        customPackPropertiesLayout = new QFormLayout();
        customPackPropertiesLayout->setObjectName("customPackPropertiesLayout");
        customPackIdLabel = new QLabel(customPackInspector);
        customPackIdLabel->setObjectName("customPackIdLabel");

        customPackPropertiesLayout->setWidget(0, QFormLayout::ItemRole::LabelRole, customPackIdLabel);

        customPackIdEdit = new QLineEdit(customPackInspector);
        customPackIdEdit->setObjectName("customPackIdEdit");

        customPackPropertiesLayout->setWidget(0, QFormLayout::ItemRole::FieldRole, customPackIdEdit);

        customPackCategoryLabel = new QLabel(customPackInspector);
        customPackCategoryLabel->setObjectName("customPackCategoryLabel");

        customPackPropertiesLayout->setWidget(1, QFormLayout::ItemRole::LabelRole, customPackCategoryLabel);

        customPackCategoryEdit = new QLineEdit(customPackInspector);
        customPackCategoryEdit->setObjectName("customPackCategoryEdit");

        customPackPropertiesLayout->setWidget(1, QFormLayout::ItemRole::FieldRole, customPackCategoryEdit);


        customPackInspectorLayout->addLayout(customPackPropertiesLayout);

        customPackValuesTabs = new QTabWidget(customPackInspector);
        customPackValuesTabs->setObjectName("customPackValuesTabs");
        stringValuesTab = new QWidget();
        stringValuesTab->setObjectName("stringValuesTab");
        stringValuesLayout = new QVBoxLayout(stringValuesTab);
        stringValuesLayout->setObjectName("stringValuesLayout");
        stringValuesTable = new QTableWidget(stringValuesTab);
        stringValuesTable->setObjectName("stringValuesTable");

        stringValuesLayout->addWidget(stringValuesTable);

        stringActionsLayout = new QHBoxLayout();
        stringActionsLayout->setObjectName("stringActionsLayout");
        addStringValueButton = new QPushButton(stringValuesTab);
        addStringValueButton->setObjectName("addStringValueButton");

        stringActionsLayout->addWidget(addStringValueButton);

        removeStringValueButton = new QPushButton(stringValuesTab);
        removeStringValueButton->setObjectName("removeStringValueButton");

        stringActionsLayout->addWidget(removeStringValueButton);


        stringValuesLayout->addLayout(stringActionsLayout);

        customPackValuesTabs->addTab(stringValuesTab, QString());
        floatValuesTab = new QWidget();
        floatValuesTab->setObjectName("floatValuesTab");
        floatValuesLayout = new QVBoxLayout(floatValuesTab);
        floatValuesLayout->setObjectName("floatValuesLayout");
        floatValuesTable = new QTableWidget(floatValuesTab);
        floatValuesTable->setObjectName("floatValuesTable");

        floatValuesLayout->addWidget(floatValuesTable);

        floatActionsLayout = new QHBoxLayout();
        floatActionsLayout->setObjectName("floatActionsLayout");
        addFloatValueButton = new QPushButton(floatValuesTab);
        addFloatValueButton->setObjectName("addFloatValueButton");

        floatActionsLayout->addWidget(addFloatValueButton);

        removeFloatValueButton = new QPushButton(floatValuesTab);
        removeFloatValueButton->setObjectName("removeFloatValueButton");

        floatActionsLayout->addWidget(removeFloatValueButton);


        floatValuesLayout->addLayout(floatActionsLayout);

        customPackValuesTabs->addTab(floatValuesTab, QString());
        intValuesTab = new QWidget();
        intValuesTab->setObjectName("intValuesTab");
        intValuesLayout = new QVBoxLayout(intValuesTab);
        intValuesLayout->setObjectName("intValuesLayout");
        intValuesTable = new QTableWidget(intValuesTab);
        intValuesTable->setObjectName("intValuesTable");

        intValuesLayout->addWidget(intValuesTable);

        intActionsLayout = new QHBoxLayout();
        intActionsLayout->setObjectName("intActionsLayout");
        addIntValueButton = new QPushButton(intValuesTab);
        addIntValueButton->setObjectName("addIntValueButton");

        intActionsLayout->addWidget(addIntValueButton);

        removeIntValueButton = new QPushButton(intValuesTab);
        removeIntValueButton->setObjectName("removeIntValueButton");

        intActionsLayout->addWidget(removeIntValueButton);


        intValuesLayout->addLayout(intActionsLayout);

        customPackValuesTabs->addTab(intValuesTab, QString());

        customPackInspectorLayout->addWidget(customPackValuesTabs);

        customPackHelpLabel = new QLabel(customPackInspector);
        customPackHelpLabel->setObjectName("customPackHelpLabel");
        customPackHelpLabel->setWordWrap(true);

        customPackInspectorLayout->addWidget(customPackHelpLabel);

        dataStudioSplitter->addWidget(customPackInspector);

        dataStudioLayout->addWidget(dataStudioSplitter);


        retranslateUi(DataStudioPage);

        QMetaObject::connectSlotsByName(DataStudioPage);
    } // setupUi

    void retranslateUi(QWidget *DataStudioPage)
    {
        newDataDocumentButton->setText(QCoreApplication::translate("DataStudioPage", "Nouveau", nullptr));
        openDataDocumentButton->setText(QCoreApplication::translate("DataStudioPage", "Ouvrir .wtdata.json\342\200\246", nullptr));
        saveDataDocumentButton->setText(QCoreApplication::translate("DataStudioPage", "Enregistrer", nullptr));
        saveAsDataDocumentButton->setText(QCoreApplication::translate("DataStudioPage", "Enregistrer sous\342\200\246", nullptr));
        dataDocumentStatusLabel->setText(QCoreApplication::translate("DataStudioPage", "Nouveau document", nullptr));
        dataDocumentNameLabel->setText(QCoreApplication::translate("DataStudioPage", "Nom du document", nullptr));
        customPackListTitle->setText(QCoreApplication::translate("DataStudioPage", "Custom Packs WinEngine", nullptr));
        addCustomPackButton->setText(QCoreApplication::translate("DataStudioPage", "Ajouter", nullptr));
        removeCustomPackButton->setText(QCoreApplication::translate("DataStudioPage", "Supprimer", nullptr));
        customPackIdLabel->setText(QCoreApplication::translate("DataStudioPage", "ID", nullptr));
        customPackCategoryLabel->setText(QCoreApplication::translate("DataStudioPage", "Cat\303\251gorie", nullptr));
        addStringValueButton->setText(QCoreApplication::translate("DataStudioPage", "Ajouter une cha\303\256ne", nullptr));
        removeStringValueButton->setText(QCoreApplication::translate("DataStudioPage", "Supprimer la s\303\251lection", nullptr));
        customPackValuesTabs->setTabText(customPackValuesTabs->indexOf(stringValuesTab), QCoreApplication::translate("DataStudioPage", "Cha\303\256nes", nullptr));
        addFloatValueButton->setText(QCoreApplication::translate("DataStudioPage", "Ajouter un r\303\251el", nullptr));
        removeFloatValueButton->setText(QCoreApplication::translate("DataStudioPage", "Supprimer la s\303\251lection", nullptr));
        customPackValuesTabs->setTabText(customPackValuesTabs->indexOf(floatValuesTab), QCoreApplication::translate("DataStudioPage", "R\303\251els", nullptr));
        addIntValueButton->setText(QCoreApplication::translate("DataStudioPage", "Ajouter un entier", nullptr));
        removeIntValueButton->setText(QCoreApplication::translate("DataStudioPage", "Supprimer la s\303\251lection", nullptr));
        customPackValuesTabs->setTabText(customPackValuesTabs->indexOf(intValuesTab), QCoreApplication::translate("DataStudioPage", "Entiers", nullptr));
        customPackHelpLabel->setText(QCoreApplication::translate("DataStudioPage", "\303\211diteur de cl\303\251s/valeurs Custom Pack. Dialogue, qu\303\252te, succ\303\250s, sc\303\250ne narrative et transitions se trouvent dans l\342\200\231atelier Game / Story Data.", nullptr));
        (void)DataStudioPage;
    } // retranslateUi

};

namespace Ui {
    class DataStudioPage: public Ui_DataStudioPage {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_DATASTUDIOPAGE_H
