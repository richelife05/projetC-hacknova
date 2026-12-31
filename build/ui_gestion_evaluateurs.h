/********************************************************************************
** Form generated from reading UI file 'gestion_evaluateurs.ui'
**
** Created by: Qt User Interface Compiler version 6.7.3
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_GESTION_EVALUATEURS_H
#define UI_GESTION_EVALUATEURS_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFrame>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QTableView>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_GestionEvaluateurs
{
public:
    QWidget *centralwidget;
    QVBoxLayout *verticalLayoutRoot;
    QFrame *frameNavbar;
    QHBoxLayout *navLayout;
    QLabel *labelNavLogo;
    QVBoxLayout *brandLayout;
    QLabel *labelNavBrand;
    QLabel *labelNavSub;
    QPushButton *btnDashboard;
    QPushButton *btnEmployes;
    QPushButton *btnSalles;
    QPushButton *btnEvaluateurs;
    QPushButton *btnParticipants;
    QPushButton *btnSponsors;
    QPushButton *btnProjets;
    QPushButton *btnNotifications;
    QPushButton *btnProfil;
    QSpacerItem *navSpacer;
    QPushButton *btnDeconnexion;
    QWidget *mainContent;
    QVBoxLayout *verticalLayoutMain;
    QLabel *pageTitle;
    QLabel *subTitle;
    QHBoxLayout *statsLayout;
    QFrame *statCardBlue;
    QVBoxLayout *statLayout1;
    QLabel *labelTotal;
    QLabel *lblTotal;
    QFrame *statCard;
    QVBoxLayout *statLayout2;
    QLabel *labelActifs;
    QLabel *lblActifs;
    QFrame *statCardRed;
    QVBoxLayout *statLayout3;
    QLabel *labelInactifs;
    QLabel *lblInactifs;
    QFrame *cardStats;
    QVBoxLayout *cardStatsLayout;
    QLabel *labelStatsTitle;
    QHBoxLayout *statsRow;
    QLabel *labelStatutPie;
    QGridLayout *barsGrid;
    QLabel *lblBarActifs;
    QProgressBar *barActifs;
    QLabel *valBarActifs;
    QLabel *lblBarInactifs;
    QProgressBar *barInactifs;
    QLabel *valBarInactifs;
    QSpacerItem *spacerMid;
    QLabel *formTitle;
    QHBoxLayout *formLayout;
    QVBoxLayout *idLayout;
    QLabel *idLabel;
    QLineEdit *inputId;
    QVBoxLayout *nomLayout;
    QLabel *nomLabel;
    QLineEdit *inputNom;
    QVBoxLayout *prenomLayout;
    QLabel *prenomLabel;
    QLineEdit *inputPrenom;
    QVBoxLayout *dureeLayout;
    QLabel *dureeLabel;
    QPushButton *btnDuree;
    QPushButton *btnAjouter;
    QPushButton *btnAnnuler;
    QSpacerItem *spacerList;
    QHBoxLayout *listHeaderLayout;
    QLabel *listTitle;
    QSpacerItem *listHeaderSpacer;
    QLineEdit *inputRecherche;
    QPushButton *btnRechercher;
    QPushButton *btnTrier;
    QPushButton *btnExporter;
    QTableView *tableEvaluateurs;
    QSpacerItem *bottomSpacer;
    QHBoxLayout *metiersLayout;
    QPushButton *btnMetier1;
    QPushButton *btnMetier2;
    QSpacerItem *metierSpacer;

    void setupUi(QMainWindow *GestionEvaluateurs)
    {
        if (GestionEvaluateurs->objectName().isEmpty())
            GestionEvaluateurs->setObjectName("GestionEvaluateurs");
        GestionEvaluateurs->resize(1450, 850);
        GestionEvaluateurs->setMinimumSize(QSize(1100, 700));
        GestionEvaluateurs->setStyleSheet(QString::fromUtf8("\n"
"QMainWindow, QWidget#centralwidget, QWidget#mainContent { background-color: #0B0F1A; color: #E5E7EB; font-family: \"Arial\"; font-size: 13px; }\n"
"QToolTip { background-color: #334155; color: #E5E7EB; border: 1px solid #818CF8; padding: 6px 10px; border-radius: 6px; }\n"
"QLabel { color: #E5E7EB; background: transparent; }\n"
"\n"
"QFrame#frameNavbar { background-color: #111827; border: 1px solid #334155; border-radius: 14px; }\n"
"QLabel#labelNavLogo { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #818CF8, stop:1 #4338CA); color: #FFFFFF; font-size: 17px; font-weight: 900; border-radius: 12px; qproperty-alignment: AlignCenter; }\n"
"QLabel#labelNavBrand { color: #FFFFFF; font-size: 15px; font-weight: 900; letter-spacing: 2px; }\n"
"QLabel#labelNavSub { color: #818CF8; font-size: 8px; font-weight: 700; letter-spacing: 2px; }\n"
"QPushButton#btnDashboard, QPushButton#btnEmployes, QPushButton#btnSalles, QPushButton#btnEvaluateurs, QPushButton#btnParticipants, QPushButton#btnSponsors, QPushButt"
                        "on#btnProjets, QPushButton#btnNotifications, QPushButton#btnProfil { background-color: transparent; color: #C7D2FE; font-size: 11px; font-weight: 800; letter-spacing: 0.5px; border: none; border-radius: 8px; padding: 8px 14px; }\n"
"QPushButton#btnDashboard:hover, QPushButton#btnEmployes:hover, QPushButton#btnSalles:hover, QPushButton#btnEvaluateurs:hover, QPushButton#btnParticipants:hover, QPushButton#btnSponsors:hover, QPushButton#btnProjets:hover, QPushButton#btnNotifications:hover, QPushButton#btnProfil:hover { background-color: #334155; color: #FFFFFF; }\n"
"QPushButton#btnEvaluateurs { background-color: #1E1B4B; color: #FFFFFF; border-bottom: 2px solid #818CF8; }\n"
"QPushButton#btnDeconnexion { background-color: transparent; color: #F87171; border: 1px solid #7F1D1D; font-size: 11px; font-weight: 800; letter-spacing: 1px; border-radius: 8px; padding: 8px 14px; }\n"
"QPushButton#btnDeconnexion:hover { background-color: #B91C1C; color: #FFFFFF; border: 1px solid #B91C1C; }\n"
"QFrame#cardStats { backgroun"
                        "d-color: #111827; border: 1px solid #334155; border-radius: 14px; }\n"
"QLabel#labelStatsTitle { color: #FFFFFF; font-size: 12px; font-weight: 800; }\n"
"QLabel#labelStatutPie { background: transparent; }\n"
"QLabel#lblBarActifs { color: #10B981; font-size: 11px; font-weight: 800; }\n"
"QLabel#lblBarInactifs { color: #F87171; font-size: 11px; font-weight: 800; }\n"
"QLabel#valBarActifs, QLabel#valBarInactifs { color: #FFFFFF; font-size: 11px; font-weight: 800; }\n"
"QProgressBar { background-color: #334155; border: none; border-radius: 4px; max-height: 8px; min-height: 8px; text-align: center; }\n"
"QProgressBar#barActifs::chunk { background-color: #10B981; border-radius: 4px; }\n"
"QProgressBar#barInactifs::chunk { background-color: #F87171; border-radius: 4px; }\n"
"\n"
"QLabel#pageTitle { color: #FFFFFF; font-size: 28px; font-weight: 900; }\n"
"QLabel#subTitle { color: #94A3B8; font-size: 13px; }\n"
"\n"
"QFrame#statCard, QFrame#statCardDistribution { background-color: #111827; border: 1px solid #334155; bo"
                        "rder-radius: 14px; }\n"
"QFrame#statCardBlue { background-color: #111827; border: 1px solid #1E1B4B; border-radius: 14px; }\n"
"QFrame#statCardRed { background-color: #111827; border: 1px solid #7F1D1D; border-radius: 14px; }\n"
"QLabel#lblInactifs { color: #F87171; font-size: 31px; font-weight: 700; }\n"
"\n"
"QLineEdit, QComboBox, QSpinBox { background-color: #0B0F1A; border: 1.5px solid #334155; border-radius: 8px; padding: 8px 12px; min-height: 20px; color: #E5E7EB; selection-background-color: #818CF8; selection-color: #FFFFFF; }\n"
"QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border: 1.5px solid #818CF8; background-color: #111827; }\n"
"QLineEdit:read-only { background-color: #334155; color: #94A3B8; }\n"
"QComboBox::drop-down { border: none; width: 24px; }\n"
"QComboBox QAbstractItemView { background-color: #111827; border: 1px solid #334155; selection-background-color: #818CF8; selection-color: #FFFFFF; color: #E5E7EB; outline: none; }\n"
"\n"
"QPushButton { border-radius: 8px; padding: 10px 18px"
                        "; font-weight: 800; font-size: 11px; letter-spacing: 1px; }\n"
"QPushButton#btnAjouter, QPushButton#btnRechercher, QPushButton#btnMetier1 { background-color: #4338CA; color: #FFFFFF; border: none; }\n"
"QPushButton#btnAjouter:hover, QPushButton#btnRechercher:hover, QPushButton#btnMetier1:hover { background-color: #818CF8; }\n"
"QPushButton#btnAnnuler, QPushButton#btnTrier { background-color: #1E293B; color: #E5E7EB; border: none; }\n"
"QPushButton#btnAnnuler:hover, QPushButton#btnTrier:hover { background-color: #94A3B8; color: #FFFFFF; }\n"
"QPushButton#btnExporter { background-color: #059669; color: #FFFFFF; border: none; }\n"
"QPushButton#btnExporter:hover { background-color: #10B981; }\n"
"QPushButton#btnMetier2 { background-color: #059669; color: #FFFFFF; border: none; }\n"
"QPushButton#btnMetier2:hover { background-color: #10B981; }\n"
"QPushButton#btnDuree { background-color: #0E7490; color: #FFFFFF; border: none; }\n"
"QPushButton#btnDuree:hover { background-color: #22D3EE; }\n"
"QPushButton#btnDuree[de"
                        "fini=\"true\"] { background-color: #059669; }\n"
"QPushButton#btnDuree[defini=\"true\"]:hover { background-color: #10B981; }\n"
"QPushButton#btnModifier { background-color: #4338CA; color: #FFFFFF; border: none; }\n"
"QPushButton#btnSupprimer { background-color: #B91C1C; color: #FFFFFF; border: none; }\n"
"\n"
"QPushButton#menuButton { background-color: transparent; color: #C7D2FE; text-align: left; border: none; padding: 13px 15px; font-size: 11px; font-weight: 800; }\n"
"QPushButton#menuButton:hover { background-color: #334155; color: #FFFFFF; }\n"
"QPushButton#menuButton:checked { background-color: #1E1B4B; color: #FFFFFF; border-bottom: 2px solid #818CF8; }\n"
"QPushButton#btnDeconnexion { background-color: transparent; color: #F87171; border: 1px solid #7F1D1D; }\n"
"QPushButton#btnDeconnexion:hover { background-color: #B91C1C; color: #FFFFFF; border: 1px solid #B91C1C; }\n"
"\n"
"QTableView { background-color: #0B0F1A; alternate-background-color: #111827; border: 1px solid #334155; border-radius: 10px; g"
                        "ridline-color: #334155; color: #E5E7EB; selection-background-color: #1E1B4B; selection-color: #FFFFFF; outline: none; }\n"
"QTableView::item { padding: 6px; border-bottom: 1px solid #334155; }\n"
"QTableView::item:selected { background-color: #1E1B4B; color: #FFFFFF; }\n"
"QHeaderView::section { background-color: #111827; color: #818CF8; padding: 12px 10px; border: none; border-right: 1px solid #334155; border-bottom: 2px solid #818CF8; font-size: 10px; font-weight: 800; letter-spacing: 1px; }\n"
"QHeaderView::section:vertical { background-color: #111827; color: #818CF8; border: none; border-bottom: 1px solid #334155; padding: 4px 10px; }\n"
"QTableView QTableCornerButton::section { background-color: #111827; border: none; }\n"
"\n"
"QScrollBar:vertical { background: #111827; width: 10px; border-radius: 5px; margin: 0; }\n"
"QScrollBar::handle:vertical { background: #334155; border-radius: 5px; min-height: 30px; }\n"
"QScrollBar::handle:vertical:hover { background: #818CF8; }\n"
"QScrollBar::add-line:vertical,"
                        " QScrollBar::sub-line:vertical { height: 0; }\n"
"QScrollBar:horizontal { background: #111827; height: 10px; border-radius: 5px; margin: 0; }\n"
"QScrollBar::handle:horizontal { background: #334155; border-radius: 5px; min-width: 30px; }\n"
"QScrollBar::handle:horizontal:hover { background: #818CF8; }\n"
"QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }\n"
"\n"
"QMessageBox, QDialog { background-color: #111827; color: #E5E7EB; }\n"
"QMessageBox QLabel { color: #E5E7EB; font-size: 13px; }\n"
"QMessageBox QPushButton, QDialog QPushButton { background-color: #4338CA; color: #FFFFFF; border: none; min-width: 80px; }\n"
"QMessageBox QPushButton:hover, QDialog QPushButton:hover { background-color: #818CF8; }\n"
"  "));
        centralwidget = new QWidget(GestionEvaluateurs);
        centralwidget->setObjectName("centralwidget");
        verticalLayoutRoot = new QVBoxLayout(centralwidget);
        verticalLayoutRoot->setSpacing(0);
        verticalLayoutRoot->setObjectName("verticalLayoutRoot");
        verticalLayoutRoot->setContentsMargins(14, 12, 14, 0);
        frameNavbar = new QFrame(centralwidget);
        frameNavbar->setObjectName("frameNavbar");
        frameNavbar->setMinimumSize(QSize(0, 78));
        frameNavbar->setMaximumSize(QSize(16777215, 78));
        frameNavbar->setFrameShape(QFrame::StyledPanel);
        navLayout = new QHBoxLayout(frameNavbar);
        navLayout->setSpacing(6);
        navLayout->setObjectName("navLayout");
        navLayout->setContentsMargins(16, 8, 16, 8);
        labelNavLogo = new QLabel(frameNavbar);
        labelNavLogo->setObjectName("labelNavLogo");
        labelNavLogo->setMinimumSize(QSize(54, 54));
        labelNavLogo->setMaximumSize(QSize(54, 54));
        labelNavLogo->setAlignment(Qt::AlignCenter);

        navLayout->addWidget(labelNavLogo);

        brandLayout = new QVBoxLayout();
        brandLayout->setSpacing(2);
        brandLayout->setObjectName("brandLayout");
        brandLayout->setContentsMargins(8, -1, 22, -1);
        labelNavBrand = new QLabel(frameNavbar);
        labelNavBrand->setObjectName("labelNavBrand");

        brandLayout->addWidget(labelNavBrand);

        labelNavSub = new QLabel(frameNavbar);
        labelNavSub->setObjectName("labelNavSub");

        brandLayout->addWidget(labelNavSub);


        navLayout->addLayout(brandLayout);

        btnDashboard = new QPushButton(frameNavbar);
        btnDashboard->setObjectName("btnDashboard");
        btnDashboard->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnDashboard);

        btnEmployes = new QPushButton(frameNavbar);
        btnEmployes->setObjectName("btnEmployes");
        btnEmployes->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnEmployes);

        btnSalles = new QPushButton(frameNavbar);
        btnSalles->setObjectName("btnSalles");
        btnSalles->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnSalles);

        btnEvaluateurs = new QPushButton(frameNavbar);
        btnEvaluateurs->setObjectName("btnEvaluateurs");
        btnEvaluateurs->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnEvaluateurs);

        btnParticipants = new QPushButton(frameNavbar);
        btnParticipants->setObjectName("btnParticipants");
        btnParticipants->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnParticipants);

        btnSponsors = new QPushButton(frameNavbar);
        btnSponsors->setObjectName("btnSponsors");
        btnSponsors->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnSponsors);

        btnProjets = new QPushButton(frameNavbar);
        btnProjets->setObjectName("btnProjets");
        btnProjets->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnProjets);

        btnNotifications = new QPushButton(frameNavbar);
        btnNotifications->setObjectName("btnNotifications");
        btnNotifications->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnNotifications);

        btnProfil = new QPushButton(frameNavbar);
        btnProfil->setObjectName("btnProfil");
        btnProfil->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnProfil);

        navSpacer = new QSpacerItem(20, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);

        navLayout->addItem(navSpacer);

        btnDeconnexion = new QPushButton(frameNavbar);
        btnDeconnexion->setObjectName("btnDeconnexion");
        btnDeconnexion->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        navLayout->addWidget(btnDeconnexion);


        verticalLayoutRoot->addWidget(frameNavbar);

        mainContent = new QWidget(centralwidget);
        mainContent->setObjectName("mainContent");
        verticalLayoutMain = new QVBoxLayout(mainContent);
        verticalLayoutMain->setSpacing(8);
        verticalLayoutMain->setObjectName("verticalLayoutMain");
        verticalLayoutMain->setContentsMargins(32, 28, 28, 14);
        pageTitle = new QLabel(mainContent);
        pageTitle->setObjectName("pageTitle");

        verticalLayoutMain->addWidget(pageTitle);

        subTitle = new QLabel(mainContent);
        subTitle->setObjectName("subTitle");

        verticalLayoutMain->addWidget(subTitle);

        statsLayout = new QHBoxLayout();
        statsLayout->setSpacing(16);
        statsLayout->setObjectName("statsLayout");
        statCardBlue = new QFrame(mainContent);
        statCardBlue->setObjectName("statCardBlue");
        statCardBlue->setMinimumSize(QSize(0, 160));
        statLayout1 = new QVBoxLayout(statCardBlue);
        statLayout1->setObjectName("statLayout1");
        statLayout1->setContentsMargins(20, -1, -1, -1);
        labelTotal = new QLabel(statCardBlue);
        labelTotal->setObjectName("labelTotal");

        statLayout1->addWidget(labelTotal);

        lblTotal = new QLabel(statCardBlue);
        lblTotal->setObjectName("lblTotal");

        statLayout1->addWidget(lblTotal);


        statsLayout->addWidget(statCardBlue);

        statCard = new QFrame(mainContent);
        statCard->setObjectName("statCard");
        statCard->setMinimumSize(QSize(0, 160));
        statLayout2 = new QVBoxLayout(statCard);
        statLayout2->setObjectName("statLayout2");
        statLayout2->setContentsMargins(20, -1, -1, -1);
        labelActifs = new QLabel(statCard);
        labelActifs->setObjectName("labelActifs");

        statLayout2->addWidget(labelActifs);

        lblActifs = new QLabel(statCard);
        lblActifs->setObjectName("lblActifs");

        statLayout2->addWidget(lblActifs);


        statsLayout->addWidget(statCard);

        statCardRed = new QFrame(mainContent);
        statCardRed->setObjectName("statCardRed");
        statCardRed->setMinimumSize(QSize(0, 160));
        statLayout3 = new QVBoxLayout(statCardRed);
        statLayout3->setObjectName("statLayout3");
        statLayout3->setContentsMargins(20, -1, -1, -1);
        labelInactifs = new QLabel(statCardRed);
        labelInactifs->setObjectName("labelInactifs");

        statLayout3->addWidget(labelInactifs);

        lblInactifs = new QLabel(statCardRed);
        lblInactifs->setObjectName("lblInactifs");

        statLayout3->addWidget(lblInactifs);


        statsLayout->addWidget(statCardRed);

        cardStats = new QFrame(mainContent);
        cardStats->setObjectName("cardStats");
        cardStats->setMinimumSize(QSize(0, 160));
        QSizePolicy sizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Preferred);
        sizePolicy.setHorizontalStretch(1);
        sizePolicy.setVerticalStretch(0);
        sizePolicy.setHeightForWidth(cardStats->sizePolicy().hasHeightForWidth());
        cardStats->setSizePolicy(sizePolicy);
        cardStatsLayout = new QVBoxLayout(cardStats);
        cardStatsLayout->setSpacing(4);
        cardStatsLayout->setObjectName("cardStatsLayout");
        cardStatsLayout->setContentsMargins(18, 10, 18, 10);
        labelStatsTitle = new QLabel(cardStats);
        labelStatsTitle->setObjectName("labelStatsTitle");

        cardStatsLayout->addWidget(labelStatsTitle);

        statsRow = new QHBoxLayout();
        statsRow->setSpacing(18);
        statsRow->setObjectName("statsRow");
        labelStatutPie = new QLabel(cardStats);
        labelStatutPie->setObjectName("labelStatutPie");
        labelStatutPie->setMinimumSize(QSize(250, 112));
        labelStatutPie->setMaximumSize(QSize(250, 112));

        statsRow->addWidget(labelStatutPie);

        barsGrid = new QGridLayout();
        barsGrid->setObjectName("barsGrid");
        barsGrid->setHorizontalSpacing(14);
        barsGrid->setVerticalSpacing(22);
        lblBarActifs = new QLabel(cardStats);
        lblBarActifs->setObjectName("lblBarActifs");

        barsGrid->addWidget(lblBarActifs, 0, 0, 1, 1);

        barActifs = new QProgressBar(cardStats);
        barActifs->setObjectName("barActifs");
        barActifs->setTextVisible(false);
        barActifs->setMaximum(1);

        barsGrid->addWidget(barActifs, 0, 1, 1, 1);

        valBarActifs = new QLabel(cardStats);
        valBarActifs->setObjectName("valBarActifs");

        barsGrid->addWidget(valBarActifs, 0, 2, 1, 1);

        lblBarInactifs = new QLabel(cardStats);
        lblBarInactifs->setObjectName("lblBarInactifs");

        barsGrid->addWidget(lblBarInactifs, 1, 0, 1, 1);

        barInactifs = new QProgressBar(cardStats);
        barInactifs->setObjectName("barInactifs");
        barInactifs->setTextVisible(false);
        barInactifs->setMaximum(1);

        barsGrid->addWidget(barInactifs, 1, 1, 1, 1);

        valBarInactifs = new QLabel(cardStats);
        valBarInactifs->setObjectName("valBarInactifs");

        barsGrid->addWidget(valBarInactifs, 1, 2, 1, 1);


        statsRow->addLayout(barsGrid);


        cardStatsLayout->addLayout(statsRow);


        statsLayout->addWidget(cardStats);


        verticalLayoutMain->addLayout(statsLayout);

        spacerMid = new QSpacerItem(20, 8, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        verticalLayoutMain->addItem(spacerMid);

        formTitle = new QLabel(mainContent);
        formTitle->setObjectName("formTitle");

        verticalLayoutMain->addWidget(formTitle);

        formLayout = new QHBoxLayout();
        formLayout->setSpacing(14);
        formLayout->setObjectName("formLayout");
        idLayout = new QVBoxLayout();
        idLayout->setObjectName("idLayout");
        idLabel = new QLabel(mainContent);
        idLabel->setObjectName("idLabel");

        idLayout->addWidget(idLabel);

        inputId = new QLineEdit(mainContent);
        inputId->setObjectName("inputId");

        idLayout->addWidget(inputId);


        formLayout->addLayout(idLayout);

        nomLayout = new QVBoxLayout();
        nomLayout->setObjectName("nomLayout");
        nomLabel = new QLabel(mainContent);
        nomLabel->setObjectName("nomLabel");

        nomLayout->addWidget(nomLabel);

        inputNom = new QLineEdit(mainContent);
        inputNom->setObjectName("inputNom");

        nomLayout->addWidget(inputNom);


        formLayout->addLayout(nomLayout);

        prenomLayout = new QVBoxLayout();
        prenomLayout->setObjectName("prenomLayout");
        prenomLabel = new QLabel(mainContent);
        prenomLabel->setObjectName("prenomLabel");

        prenomLayout->addWidget(prenomLabel);

        inputPrenom = new QLineEdit(mainContent);
        inputPrenom->setObjectName("inputPrenom");

        prenomLayout->addWidget(inputPrenom);


        formLayout->addLayout(prenomLayout);

        dureeLayout = new QVBoxLayout();
        dureeLayout->setObjectName("dureeLayout");
        dureeLabel = new QLabel(mainContent);
        dureeLabel->setObjectName("dureeLabel");

        dureeLayout->addWidget(dureeLabel);

        btnDuree = new QPushButton(mainContent);
        btnDuree->setObjectName("btnDuree");
        btnDuree->setMinimumSize(QSize(110, 42));
        btnDuree->setCursor(QCursor(Qt::CursorShape::PointingHandCursor));

        dureeLayout->addWidget(btnDuree);


        formLayout->addLayout(dureeLayout);

        btnAjouter = new QPushButton(mainContent);
        btnAjouter->setObjectName("btnAjouter");
        btnAjouter->setMinimumSize(QSize(88, 42));

        formLayout->addWidget(btnAjouter);

        btnAnnuler = new QPushButton(mainContent);
        btnAnnuler->setObjectName("btnAnnuler");
        btnAnnuler->setMinimumSize(QSize(88, 42));

        formLayout->addWidget(btnAnnuler);


        verticalLayoutMain->addLayout(formLayout);

        spacerList = new QSpacerItem(20, 12, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        verticalLayoutMain->addItem(spacerList);

        listHeaderLayout = new QHBoxLayout();
        listHeaderLayout->setObjectName("listHeaderLayout");
        listTitle = new QLabel(mainContent);
        listTitle->setObjectName("listTitle");

        listHeaderLayout->addWidget(listTitle);

        listHeaderSpacer = new QSpacerItem(40, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);

        listHeaderLayout->addItem(listHeaderSpacer);

        inputRecherche = new QLineEdit(mainContent);
        inputRecherche->setObjectName("inputRecherche");
        inputRecherche->setMinimumSize(QSize(300, 0));

        listHeaderLayout->addWidget(inputRecherche);

        btnRechercher = new QPushButton(mainContent);
        btnRechercher->setObjectName("btnRechercher");

        listHeaderLayout->addWidget(btnRechercher);

        btnTrier = new QPushButton(mainContent);
        btnTrier->setObjectName("btnTrier");

        listHeaderLayout->addWidget(btnTrier);

        btnExporter = new QPushButton(mainContent);
        btnExporter->setObjectName("btnExporter");

        listHeaderLayout->addWidget(btnExporter);


        verticalLayoutMain->addLayout(listHeaderLayout);

        tableEvaluateurs = new QTableView(mainContent);
        tableEvaluateurs->setObjectName("tableEvaluateurs");
        tableEvaluateurs->setMinimumSize(QSize(0, 150));
        tableEvaluateurs->setAlternatingRowColors(true);
        tableEvaluateurs->setShowGrid(true);
        tableEvaluateurs->setSortingEnabled(false);
        tableEvaluateurs->setSelectionMode(QAbstractItemView::SingleSelection);

        verticalLayoutMain->addWidget(tableEvaluateurs);

        bottomSpacer = new QSpacerItem(20, 5, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);

        verticalLayoutMain->addItem(bottomSpacer);

        metiersLayout = new QHBoxLayout();
        metiersLayout->setSpacing(14);
        metiersLayout->setObjectName("metiersLayout");
        btnMetier1 = new QPushButton(mainContent);
        btnMetier1->setObjectName("btnMetier1");
        btnMetier1->setMinimumSize(QSize(0, 42));
        btnMetier1->setMaximumSize(QSize(16777215, 42));

        metiersLayout->addWidget(btnMetier1);

        btnMetier2 = new QPushButton(mainContent);
        btnMetier2->setObjectName("btnMetier2");
        btnMetier2->setMinimumSize(QSize(0, 42));
        btnMetier2->setMaximumSize(QSize(16777215, 42));

        metiersLayout->addWidget(btnMetier2);

        metierSpacer = new QSpacerItem(20, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);

        metiersLayout->addItem(metierSpacer);


        verticalLayoutMain->addLayout(metiersLayout);


        verticalLayoutRoot->addWidget(mainContent);

        GestionEvaluateurs->setCentralWidget(centralwidget);

        retranslateUi(GestionEvaluateurs);

        QMetaObject::connectSlotsByName(GestionEvaluateurs);
    } // setupUi

    void retranslateUi(QMainWindow *GestionEvaluateurs)
    {
        GestionEvaluateurs->setWindowTitle(QCoreApplication::translate("GestionEvaluateurs", "HACKNOVA \342\200\224 Smart Hackathon Management", nullptr));
        labelNavLogo->setText(QCoreApplication::translate("GestionEvaluateurs", "HN", nullptr));
        labelNavBrand->setText(QCoreApplication::translate("GestionEvaluateurs", "HACKNOVA", nullptr));
        labelNavSub->setText(QCoreApplication::translate("GestionEvaluateurs", "SMART HACKATHON", nullptr));
        btnDashboard->setText(QCoreApplication::translate("GestionEvaluateurs", "TABLEAU DE BORD", nullptr));
        btnEmployes->setText(QCoreApplication::translate("GestionEvaluateurs", "\360\237\221\244 EMPLOY\303\211S", nullptr));
        btnSalles->setText(QCoreApplication::translate("GestionEvaluateurs", "\360\237\217\233 SALLES", nullptr));
        btnEvaluateurs->setText(QCoreApplication::translate("GestionEvaluateurs", "\360\237\223\212 \303\211VALUATEURS", nullptr));
        btnParticipants->setText(QCoreApplication::translate("GestionEvaluateurs", "\360\237\221\245 PARTICIPANTS", nullptr));
        btnSponsors->setText(QCoreApplication::translate("GestionEvaluateurs", "\360\237\244\235 SPONSORS", nullptr));
        btnProjets->setText(QCoreApplication::translate("GestionEvaluateurs", "\360\237\222\241 PROJETS", nullptr));
        btnNotifications->setText(QCoreApplication::translate("GestionEvaluateurs", "NOTIFICATIONS", nullptr));
        btnProfil->setText(QCoreApplication::translate("GestionEvaluateurs", "PROFIL", nullptr));
        btnDeconnexion->setText(QCoreApplication::translate("GestionEvaluateurs", "D\303\211CONNEXION", nullptr));
        pageTitle->setText(QCoreApplication::translate("GestionEvaluateurs", "Gestion des \303\251valuateurs", nullptr));
        subTitle->setText(QCoreApplication::translate("GestionEvaluateurs", "Entit\303\251 : \303\251valuateur  \342\200\242  Utilisateurs : Responsables", nullptr));
        labelTotal->setText(QCoreApplication::translate("GestionEvaluateurs", "Nombre total d'\303\251valuateurs", nullptr));
        labelTotal->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "color:#94A3B8;", nullptr));
        lblTotal->setText(QCoreApplication::translate("GestionEvaluateurs", "6", nullptr));
        lblTotal->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "color:#FFFFFF;font-size:31px;font-weight:700;", nullptr));
        labelActifs->setText(QCoreApplication::translate("GestionEvaluateurs", "Disponibles (actifs)", nullptr));
        labelActifs->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "color:#94A3B8;", nullptr));
        lblActifs->setText(QCoreApplication::translate("GestionEvaluateurs", "4", nullptr));
        lblActifs->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "color:#FFFFFF;font-size:31px;font-weight:700;", nullptr));
        labelInactifs->setText(QCoreApplication::translate("GestionEvaluateurs", "Non disponibles (inactifs)", nullptr));
        labelInactifs->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "color:#F87171;", nullptr));
        lblInactifs->setText(QCoreApplication::translate("GestionEvaluateurs", "2", nullptr));
        labelStatsTitle->setText(QCoreApplication::translate("GestionEvaluateurs", "\360\237\223\212 Statistiques des \303\251valuateurs", nullptr));
        labelStatutPie->setText(QString());
        lblBarActifs->setText(QCoreApplication::translate("GestionEvaluateurs", "Actifs", nullptr));
        valBarActifs->setText(QCoreApplication::translate("GestionEvaluateurs", "0", nullptr));
        lblBarInactifs->setText(QCoreApplication::translate("GestionEvaluateurs", "Inactifs", nullptr));
        valBarInactifs->setText(QCoreApplication::translate("GestionEvaluateurs", "0", nullptr));
        formTitle->setText(QCoreApplication::translate("GestionEvaluateurs", "Informations de l'\303\251valuateur", nullptr));
        formTitle->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "font-size:16px;font-weight:800;color:#FFFFFF;", nullptr));
        idLabel->setText(QCoreApplication::translate("GestionEvaluateurs", "ID \303\251valuateur", nullptr));
        idLabel->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "font-weight:800;color:#94A3B8;font-size:10px;letter-spacing:1px;", nullptr));
        inputId->setPlaceholderText(QCoreApplication::translate("GestionEvaluateurs", "E007", nullptr));
        nomLabel->setText(QCoreApplication::translate("GestionEvaluateurs", "Nom", nullptr));
        nomLabel->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "font-weight:800;color:#94A3B8;font-size:10px;letter-spacing:1px;", nullptr));
        inputNom->setPlaceholderText(QCoreApplication::translate("GestionEvaluateurs", "Nom", nullptr));
        prenomLabel->setText(QCoreApplication::translate("GestionEvaluateurs", "Pr\303\251nom", nullptr));
        prenomLabel->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "font-weight:800;color:#94A3B8;font-size:10px;letter-spacing:1px;", nullptr));
        inputPrenom->setPlaceholderText(QCoreApplication::translate("GestionEvaluateurs", "Pr\303\251nom", nullptr));
        dureeLabel->setText(QCoreApplication::translate("GestionEvaluateurs", "Emploi du temps", nullptr));
        dureeLabel->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "font-weight:800;color:#94A3B8;font-size:10px;letter-spacing:1px;", nullptr));
        btnDuree->setText(QCoreApplication::translate("GestionEvaluateurs", "Dur\303\251e", nullptr));
        btnAjouter->setText(QCoreApplication::translate("GestionEvaluateurs", "Ajouter", nullptr));
        btnAnnuler->setText(QCoreApplication::translate("GestionEvaluateurs", "Annuler", nullptr));
        listTitle->setText(QCoreApplication::translate("GestionEvaluateurs", "Liste des \303\251valuateurs", nullptr));
        listTitle->setStyleSheet(QCoreApplication::translate("GestionEvaluateurs", "font-size:16px;font-weight:800;color:#FFFFFF;", nullptr));
        inputRecherche->setPlaceholderText(QCoreApplication::translate("GestionEvaluateurs", "Rechercher un \303\251valuateur...", nullptr));
        btnRechercher->setText(QCoreApplication::translate("GestionEvaluateurs", "Rechercher", nullptr));
        btnTrier->setText(QCoreApplication::translate("GestionEvaluateurs", "Trier", nullptr));
        btnExporter->setText(QCoreApplication::translate("GestionEvaluateurs", "Exporter", nullptr));
        btnMetier1->setText(QCoreApplication::translate("GestionEvaluateurs", "\342\227\206  M\303\251tier 1 : Tech Challenge Analyst", nullptr));
        btnMetier2->setText(QCoreApplication::translate("GestionEvaluateurs", "\342\227\206  M\303\251tier 2 : Project Feasibility Analyst", nullptr));
    } // retranslateUi

};

namespace Ui {
    class GestionEvaluateurs: public Ui_GestionEvaluateurs {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_GESTION_EVALUATEURS_H
