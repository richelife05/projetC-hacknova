#include "mainwindow.h"
#include "arduinolink.h"
#include "customchart.h"
#include "metiersdialog.h"

#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_arduino(new ArduinoLink(this))
{
    setWindowTitle("HACKNOVA — Smart Hackathon Management | Gestion des sponsors");
    resize(1360, 780);

    m_manager.initialiserColonnesRfid();
    m_manager.initialiserColonnesMetiers();

    auto *central = new QWidget(this);
    setCentralWidget(central);

    auto *rootGrid = new QGridLayout(central);
    rootGrid->setContentsMargins(14, 14, 14, 14);
    rootGrid->setSpacing(12);

    // =========================================================================
    // CARTE PRINCIPALE GAUCHE-HAUT : Recherche + Arduino + Tableau Sponsors
    // =========================================================================
    auto *cardTable = new QFrame(central);
    cardTable->setObjectName("card");
    auto *layoutCardTable = new QVBoxLayout(cardTable);
    layoutCardTable->setContentsMargins(14, 14, 14, 14);
    layoutCardTable->setSpacing(10);

    // Ligne 1 : Recherche + RECHERCHER + TRIER + EXPORTER + MÉTIERS QR
    auto *rowSearch = new QHBoxLayout();
    rowSearch->setSpacing(8);
    m_editRecherche = new QLineEdit(cardTable);
    m_editRecherche->setPlaceholderText("Rechercher un sponsor par son id ou nom...");
    m_editRecherche->setMinimumHeight(36);

    auto *btnRechercher = new QPushButton("RECHERCHER", cardTable);
    btnRechercher->setObjectName("btnIndigo");
    btnRechercher->setMinimumHeight(36);

    auto *btnTrier = new QPushButton("TRIER", cardTable);
    btnTrier->setObjectName("btnSlate");
    btnTrier->setMinimumHeight(36);

    auto *btnExporter = new QPushButton("EXPORTER", cardTable);
    btnExporter->setObjectName("btnGreen");
    btnExporter->setMinimumHeight(36);

    auto *btnMetiersQR = new QPushButton("MÉTIERS QR && PASS", cardTable);
    btnMetiersQR->setObjectName("btnCyan");
    btnMetiersQR->setMinimumHeight(36);

    rowSearch->addWidget(m_editRecherche, 1);
    rowSearch->addWidget(btnRechercher);
    rowSearch->addWidget(btnTrier);
    rowSearch->addWidget(btnExporter);
    rowSearch->addWidget(btnMetiersQR);

    // Ligne 2 : Port Série + PORTS + CONNECTER ARDUINO + Statut + AFFECTER RFID
    auto *rowArduino = new QHBoxLayout();
    rowArduino->setSpacing(8);
    auto *lblPort = new QLabel("Port Série :", cardTable);
    lblPort->setStyleSheet("color:#CBD5E1; font-weight:600;");
    m_comboPorts = new QComboBox(cardTable);
    m_comboPorts->setMinimumWidth(140);
    m_comboPorts->setMinimumHeight(32);

    auto *btnPorts = new QPushButton("PORTS", cardTable);
    btnPorts->setObjectName("btnSlate");
    btnPorts->setMinimumHeight(32);

    m_btnConnecterArduino = new QPushButton("CONNECTER ARDUINO", cardTable);
    m_btnConnecterArduino->setObjectName("btnIndigo");
    m_btnConnecterArduino->setMinimumHeight(32);

    m_btnAffecterRfid = new QPushButton("AFFECTER RFID", cardTable);
    m_btnAffecterRfid->setObjectName("btnSlate");
    m_btnAffecterRfid->setMinimumHeight(32);
    m_btnAffecterRfid->setEnabled(false);

    m_labelStatutArduino = new QLabel("Arduino : Déconnecté", cardTable);
    m_labelStatutArduino->setStyleSheet("color:#94A3B8; font-size:12px;");

    rowArduino->addWidget(lblPort);
    rowArduino->addWidget(m_comboPorts);
    rowArduino->addWidget(btnPorts);
    rowArduino->addWidget(m_btnConnecterArduino);
    rowArduino->addWidget(m_btnAffecterRfid);
    rowArduino->addWidget(m_labelStatutArduino, 1);

    // Tableau des sponsors (identique à la capture)
    m_table = new QTableWidget(0, 8, cardTable);
    m_table->setHorizontalHeaderLabels({
        "ID", "Nom entreprise", "Contact", "Statut", "Type sponsor",
        "Score & Priorité", "Heure sortie", "Action"
    });
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(7, QHeaderView::Fixed);
    m_table->setColumnWidth(7, 175);
    m_table->verticalHeader()->setDefaultSectionSize(44);
    m_table->verticalHeader()->setVisible(true);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(false);
    m_table->setShowGrid(true);

    layoutCardTable->addLayout(rowSearch);
    layoutCardTable->addLayout(rowArduino);
    layoutCardTable->addWidget(m_table, 1);

    // =========================================================================
    // CARTE DROITE-HAUT : Ajouter un sponsor
    // =========================================================================
    auto *cardForm = new QFrame(central);
    cardForm->setObjectName("card");
    cardForm->setMinimumWidth(315);
    cardForm->setMaximumWidth(350);
    auto *layoutForm = new QVBoxLayout(cardForm);
    layoutForm->setContentsMargins(16, 16, 16, 16);
    layoutForm->setSpacing(8);

    m_labelTitreForm = new QLabel("Ajouter un sponsor", cardForm);
    m_labelTitreForm->setStyleSheet("font-size:15px; font-weight:700; color:#F8FAFC;");
    auto *subForm = new QLabel("Gérez les partenaires et sponsors", cardForm);
    subForm->setStyleSheet("font-size:11px; color:#94A3B8; margin-bottom:4px;");

    auto makeFieldLabel = [cardForm](const QString &txt) {
        auto *l = new QLabel(txt, cardForm);
        l->setStyleSheet("font-size:10px; font-weight:700; color:#94A3B8; margin-top:4px;");
        return l;
    };

    m_editId = new QLineEdit(cardForm);
    m_editId->setPlaceholderText("Auto (ou SPO-101)");
    m_editId->setMinimumHeight(34);

    m_editNom = new QLineEdit(cardForm);
    m_editNom->setPlaceholderText("Nom de l'entreprise (lettres uniquement)");
    m_editNom->setMinimumHeight(34);

    m_editContact = new QLineEdit(cardForm);
    m_editContact->setPlaceholderText("Nom du contact (lettres uniquement)");
    m_editContact->setMinimumHeight(34);

    m_comboType = new QComboBox(cardForm);
    m_comboType->addItems({"Gold", "Silver", "Bronze"});
    m_comboType->setMinimumHeight(34);

    m_comboStatut = new QComboBox(cardForm);
    m_comboStatut->addItems({"Actif", "Inactif"});
    m_comboStatut->setMinimumHeight(34);

    m_btnValiderForm = new QPushButton("AJOUTER", cardForm);
    m_btnValiderForm->setObjectName("btnGreen");
    m_btnValiderForm->setMinimumHeight(38);

    auto *btnAnnuler = new QPushButton("ANNULER", cardForm);
    btnAnnuler->setObjectName("btnSlate");
    btnAnnuler->setMinimumHeight(36);

    layoutForm->addWidget(m_labelTitreForm);
    layoutForm->addWidget(subForm);
    layoutForm->addWidget(makeFieldLabel("ID SPONSOR"));
    layoutForm->addWidget(m_editId);
    layoutForm->addWidget(makeFieldLabel("NOM ENTREPRISE"));
    layoutForm->addWidget(m_editNom);
    layoutForm->addWidget(makeFieldLabel("CONTACT"));
    layoutForm->addWidget(m_editContact);
    layoutForm->addWidget(makeFieldLabel("TYPE SPONSOR"));
    layoutForm->addWidget(m_comboType);
    layoutForm->addWidget(makeFieldLabel("STATUT"));
    layoutForm->addWidget(m_comboStatut);
    layoutForm->addSpacing(6);
    layoutForm->addWidget(m_btnValiderForm);
    layoutForm->addWidget(btnAnnuler);
    layoutForm->addStretch();

    // =========================================================================
    // LIGNE BAS : 3 CARTES
    // =========================================================================
    auto *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(12);

    // Bas-Gauche : Smart Pack Builder Contrat PDF
    auto *cardSmartPack = new QFrame(central);
    cardSmartPack->setObjectName("card");
    auto *layoutPack = new QVBoxLayout(cardSmartPack);
    layoutPack->setContentsMargins(16, 14, 16, 14);
    layoutPack->setSpacing(10);

    auto *titlePack = new QLabel("Smart Pack Builder  Contrat PDF", cardSmartPack);
    titlePack->setStyleSheet("font-size:14px; font-weight:700; color:#F8FAFC;");
    auto *lblBudgetPack = new QLabel("Budget du Sponsor (DT) :", cardSmartPack);
    lblBudgetPack->setStyleSheet("font-size:12px; color:#94A3B8;");

    m_spinBudgetPack = new QSpinBox(cardSmartPack);
    m_spinBudgetPack->setRange(0, 500000);
    m_spinBudgetPack->setSingleStep(500);
    m_spinBudgetPack->setValue(5000);
    m_spinBudgetPack->setMinimumHeight(36);

    m_labelPackRecommande = new QLabel("Recommandé : PACK GOLD ★★★", cardSmartPack);
    m_labelPackRecommande->setStyleSheet("font-size:12px; font-weight:700; color:#F59E0B;");

    auto *btnGenPdf = new QPushButton("GÉNÉRER CONTRAT PDF", cardSmartPack);
    btnGenPdf->setObjectName("btnIndigo");
    btnGenPdf->setMinimumHeight(38);

    layoutPack->addWidget(titlePack);
    layoutPack->addWidget(lblBudgetPack);
    layoutPack->addWidget(m_spinBudgetPack);
    layoutPack->addWidget(m_labelPackRecommande);
    layoutPack->addWidget(btnGenPdf);
    layoutPack->addStretch();

    // Bas-Centre : Dashboard Objectifs Sponsoring
    auto *cardDash = new QFrame(central);
    cardDash->setObjectName("card");
    auto *layoutDash = new QVBoxLayout(cardDash);
    layoutDash->setContentsMargins(16, 14, 16, 14);
    layoutDash->setSpacing(10);

    auto *titleDash = new QLabel("Dashboard Objectifs Sponsoring", cardDash);
    titleDash->setStyleSheet("font-size:14px; font-weight:700; color:#F8FAFC;");

    m_labelObjFinancier = new QLabel("Objectif Financier Globale (85%)", cardDash);
    m_labelObjFinancier->setStyleSheet("font-size:12px; color:#94A3B8;");
    m_barObjFinancier = new QProgressBar(cardDash);
    m_barObjFinancier->setRange(0, 100);
    m_barObjFinancier->setValue(85);
    m_barObjFinancier->setMinimumHeight(24);
    m_barObjFinancier->setStyleSheet(
        "QProgressBar { background:#242C42; border:none; border-radius:6px; text-align:center; color:#FFF; font-weight:700; }"
        "QProgressBar::chunk { background:#10B981; border-radius:6px; }");

    m_labelTauxConv = new QLabel("Taux de Conversion & Signature (92%)", cardDash);
    m_labelTauxConv->setStyleSheet("font-size:12px; color:#94A3B8;");
    m_barTauxConv = new QProgressBar(cardDash);
    m_barTauxConv->setRange(0, 100);
    m_barTauxConv->setValue(92);
    m_barTauxConv->setMinimumHeight(24);
    m_barTauxConv->setStyleSheet(
        "QProgressBar { background:#242C42; border:none; border-radius:6px; text-align:center; color:#FFF; font-weight:700; }"
        "QProgressBar::chunk { background:#635BFF; border-radius:6px; }");

    layoutDash->addWidget(titleDash);
    layoutDash->addWidget(m_labelObjFinancier);
    layoutDash->addWidget(m_barObjFinancier);
    layoutDash->addWidget(m_labelTauxConv);
    layoutDash->addWidget(m_barTauxConv);
    layoutDash->addStretch();

    bottomRow->addWidget(cardSmartPack, 1);
    bottomRow->addWidget(cardDash, 1);

    // Bas-Droite : Statistiques des sponsors
    auto *cardStats = new QFrame(central);
    cardStats->setObjectName("card");
    cardStats->setMinimumWidth(315);
    cardStats->setMaximumWidth(350);
    auto *layoutStats = new QVBoxLayout(cardStats);
    layoutStats->setContentsMargins(16, 14, 16, 14);
    auto *titleStats = new QLabel("Statistiques des sponsors", cardStats);
    titleStats->setStyleSheet("font-size:14px; font-weight:700; color:#F8FAFC;");
    m_chart = new CustomChart(cardStats);
    layoutStats->addWidget(titleStats);
    layoutStats->addWidget(m_chart, 1);

    // Placement sur la grille (fidèle à la capture)
    rootGrid->addWidget(cardTable, 0, 0);
    rootGrid->addWidget(cardForm, 0, 1);
    rootGrid->addLayout(bottomRow, 1, 0);
    rootGrid->addWidget(cardStats, 1, 1);
    rootGrid->setRowStretch(0, 3);
    rootGrid->setRowStretch(1, 1);
    rootGrid->setColumnStretch(0, 1);

    appliquerStyle();

    // Connexions
    connect(btnRechercher, &QPushButton::clicked, this, &MainWindow::chargerSponsors);
    connect(m_editRecherche, &QLineEdit::textChanged, this, &MainWindow::chargerSponsors);
    connect(btnTrier, &QPushButton::clicked, this, &MainWindow::basculerTri);
    connect(btnExporter, &QPushButton::clicked, this, &MainWindow::exporterListeCsv);
    connect(btnMetiersQR, &QPushButton::clicked, this, &MainWindow::ouvrirMetiersInnovants);

    connect(m_btnValiderForm, &QPushButton::clicked, this, &MainWindow::soumettreFormulaire);
    connect(btnAnnuler, &QPushButton::clicked, this, &MainWindow::annulerEdition);

    connect(m_spinBudgetPack, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::mettreAJourPackRecommande);
    connect(btnGenPdf, &QPushButton::clicked, this, &MainWindow::genererContratSmartPack);

    connect(btnPorts, &QPushButton::clicked, this, &MainWindow::rafraichirPortsArduino);
    connect(m_btnConnecterArduino, &QPushButton::clicked, this, &MainWindow::basculerConnexionArduino);
    connect(m_btnAffecterRfid, &QPushButton::clicked, this, &MainWindow::activerModeAffectationRfid);
    connect(m_arduino, &ArduinoLink::messageRecu, this, &MainWindow::surMessageArduino);
    connect(m_arduino, &ArduinoLink::erreurSerie, this, &MainWindow::surErreurArduino);

    rafraichirPortsArduino();
    chargerSponsors();
}

void MainWindow::appliquerStyle()
{
    setStyleSheet(
        "QMainWindow, QWidget { background-color:#0B1120; color:#E2E8F0; font-family:'Segoe UI', sans-serif; }"
        "QFrame#card { background-color:#131B2E; border:1px solid #242C42; border-radius:12px; }"
        "QLineEdit, QComboBox, QSpinBox { background-color:#0F172A; color:#F8FAFC; border:1px solid #2D3748; "
        "border-radius:8px; padding:6px 10px; font-size:12px; }"
        "QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border:1px solid #635BFF; }"
        "QTableWidget { background-color:#131B2E; gridline-color:#242C42; border:1px solid #242C42; "
        "border-radius:8px; color:#E2E8F0; font-size:12px; }"
        "QTableWidget::item:selected { background-color:#1E293B; }"
        "QHeaderView::section { background-color:#1B243B; color:#CBD5E1; border:none; border-bottom:1px solid #242C42; "
        "padding:8px; font-weight:700; font-size:12px; }"
        "QTableCornerButton::section { background-color:#1B243B; border:none; }"
        "QPushButton { border:none; border-radius:8px; padding:6px 14px; font-weight:700; font-size:11px; color:#FFFFFF; }"
        "QPushButton#btnIndigo { background-color:#635BFF; }"
        "QPushButton#btnIndigo:hover { background-color:#5046E5; }"
        "QPushButton#btnGreen { background-color:#10B981; }"
        "QPushButton#btnGreen:hover { background-color:#059669; }"
        "QPushButton#btnSlate { background-color:#242C42; color:#CBD5E1; }"
        "QPushButton#btnSlate:hover { background-color:#334155; }"
        "QPushButton#btnCyan { background-color:#0EA5E9; }"
        "QPushButton#btnCyan:hover { background-color:#0284C7; }"
        "QPushButton#btnRowEdit { background-color:#635BFF; padding:4px 10px; border-radius:6px; font-size:10px; }"
        "QPushButton#btnRowEdit:hover { background-color:#4F46E5; }"
        "QPushButton#btnRowDel { background-color:#EF4444; padding:4px 10px; border-radius:6px; font-size:10px; }"
        "QPushButton#btnRowDel:hover { background-color:#DC2626; }");
}

void MainWindow::chargerSponsors()
{
    m_sponsors = m_manager.lister(m_editRecherche->text(), m_trier);
    m_table->setRowCount(0);

    for (int i = 0; i < m_sponsors.size(); ++i) {
        const SponsorRecord &r = m_sponsors[i];
        const SponsorInsight ins = m_manager.analyserSponsor(r, m_sponsors);

        const int row = m_table->rowCount();
        m_table->insertRow(row);

        m_table->setItem(row, 0, new QTableWidgetItem(r.id));
        m_table->setItem(row, 1, new QTableWidgetItem(r.nomEntreprise));
        m_table->setItem(row, 2, new QTableWidgetItem(r.contact));
        m_table->setItem(row, 3, new QTableWidgetItem(r.statut));
        m_table->setItem(row, 4, new QTableWidgetItem(r.typeSponsor));
        m_table->setItem(row, 5, new QTableWidgetItem(
            QString("%1/100\n(%2)").arg(ins.scoreFiabilite).arg(ins.priorite)));
        m_table->setItem(row, 6, new QTableWidgetItem(
            r.dateSortie.trimmed().isEmpty() ? QString("-") : r.dateSortie));

        auto *actionWidget = new QWidget(m_table);
        auto *actionLayout = new QHBoxLayout(actionWidget);
        actionLayout->setContentsMargins(4, 4, 4, 4);
        actionLayout->setSpacing(6);

        auto *btnMod = new QPushButton("MODIFIER", actionWidget);
        btnMod->setObjectName("btnRowEdit");
        auto *btnSup = new QPushButton("SUPPRIMER", actionWidget);
        btnSup->setObjectName("btnRowDel");

        actionLayout->addWidget(btnMod);
        actionLayout->addWidget(btnSup);
        m_table->setCellWidget(row, 7, actionWidget);

        connect(btnMod, &QPushButton::clicked, this, [this, row]() {
            chargerSponsorPourEdition(row);
        });
        connect(btnSup, &QPushButton::clicked, this, [this, row]() {
            supprimerSponsorLigne(row);
        });
    }

    mettreAJourDashboard();
}

void MainWindow::mettreAJourDashboard()
{
    const QMap<QString, int> stats = m_manager.statistiquesParType();
    m_chart->setStats(stats.value("Gold"), stats.value("Silver"), stats.value("Bronze"));

    int actifs = 0;
    double budgetActif = 0.0;
    for (const SponsorRecord &r : m_sponsors) {
        if (r.statut.compare("Actif", Qt::CaseInsensitive) == 0) {
            actifs++;
            budgetActif += r.budgetDt;
        }
    }

    const int pctFinancier = m_sponsors.isEmpty()
        ? 0
        : qBound(0, qRound((budgetActif / 35000.0) * 100.0), 100);
    const int pctConv = m_sponsors.isEmpty()
        ? 0
        : qBound(0, qRound((actifs * 100.0) / m_sponsors.size()), 100);

    m_labelObjFinancier->setText(QString("Objectif Financier Globale (%1%)").arg(pctFinancier));
    m_barObjFinancier->setValue(pctFinancier);
    m_labelTauxConv->setText(QString("Taux de Conversion & Signature (%1%)").arg(pctConv));
    m_barTauxConv->setValue(pctConv);
}

void MainWindow::basculerTri()
{
    m_trier = !m_trier;
    chargerSponsors();
}

void MainWindow::exporterListeCsv()
{
    const QString chemin = QFileDialog::getSaveFileName(
        this, "Exporter la liste des sponsors", "sponsors_hacknova.csv", "CSV (*.csv)");
    if (chemin.isEmpty())
        return;

    QFile file(chemin);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, "Erreur", "Impossible d'écrire le fichier CSV.");
        return;
    }

    QTextStream out(&file);
    out << "ID;Nom entreprise;Contact;Statut;Type sponsor;Budget DT;RFID UID;Heure sortie\n";
    for (const SponsorRecord &r : m_sponsors) {
        out << r.id << ";" << r.nomEntreprise << ";" << r.contact << ";"
            << r.statut << ";" << r.typeSponsor << ";" << r.budgetDt << ";"
            << r.rfidUid << ";" << r.dateSortie << "\n";
    }
    QMessageBox::information(this, "Export réussi", "Fichier exporté :\n" + chemin);
}

void MainWindow::soumettreFormulaire()
{
    QString id = m_editId->text().trimmed();
    const QString nom = m_editNom->text().trimmed();
    const QString contact = m_editContact->text().trimmed();
    const QString type = m_comboType->currentText();
    const QString statut = m_comboStatut->currentText();

    if (nom.isEmpty()) {
        QMessageBox::warning(this, "Champ requis", "Veuillez saisir le nom de l'entreprise.");
        return;
    }

    if (m_idEnEdition.isEmpty()) {
        if (id.isEmpty())
            id = m_manager.genererProchainId();
        SponsorManager s(id, nom, contact, statut, type, SponsorManager::budgetParDefautPourType(type));
        if (s.ajouter()) {
            annulerEdition();
            chargerSponsors();
        } else {
            QMessageBox::critical(this, "Erreur SQL", "Impossible d'ajouter ce sponsor.");
        }
    } else {
        SponsorManager s(m_idEnEdition, nom, contact, statut, type, SponsorManager::budgetParDefautPourType(type));
        if (s.modifier()) {
            annulerEdition();
            chargerSponsors();
        } else {
            QMessageBox::critical(this, "Erreur SQL", "Impossible de modifier ce sponsor.");
        }
    }
}

void MainWindow::chargerSponsorPourEdition(int row)
{
    if (row < 0 || row >= m_sponsors.size())
        return;

    const SponsorRecord &r = m_sponsors[row];
    m_idEnEdition = r.id;
    m_editId->setText(r.id);
    m_editId->setReadOnly(true);
    m_editNom->setText(r.nomEntreprise);
    m_editContact->setText(r.contact);
    m_comboType->setCurrentText(r.typeSponsor);
    m_comboStatut->setCurrentText(r.statut);

    m_labelTitreForm->setText("Modifier le sponsor");
    m_btnValiderForm->setText("ENREGISTRER");
}

void MainWindow::annulerEdition()
{
    m_idEnEdition.clear();
    m_editId->clear();
    m_editId->setReadOnly(false);
    m_editNom->clear();
    m_editContact->clear();
    m_comboType->setCurrentText("Gold");
    m_comboStatut->setCurrentText("Actif");
    m_labelTitreForm->setText("Ajouter un sponsor");
    m_btnValiderForm->setText("AJOUTER");
}

void MainWindow::supprimerSponsorLigne(int row)
{
    if (row < 0 || row >= m_sponsors.size())
        return;

    const SponsorRecord &r = m_sponsors[row];
    if (QMessageBox::question(this, "Confirmation",
                              QString("Supprimer le sponsor %1 (%2) ?").arg(r.id, r.nomEntreprise))
        != QMessageBox::Yes) {
        return;
    }

    if (m_manager.supprimer(r.id)) {
        if (m_idEnEdition == r.id)
            annulerEdition();
        chargerSponsors();
    } else {
        QMessageBox::critical(this, "Erreur SQL", "Impossible de supprimer ce sponsor.");
    }
}

void MainWindow::mettreAJourPackRecommande(int budgetDt)
{
    m_labelPackRecommande->setText("Recommandé : " + SponsorManager::packPourBudget(budgetDt));
}

SponsorRecord MainWindow::sponsorSelectionneOuPremier() const
{
    const int row = m_table->currentRow();
    if (row >= 0 && row < m_sponsors.size())
        return m_sponsors[row];
    if (!m_sponsors.isEmpty())
        return m_sponsors.first();
    return SponsorRecord{};
}

void MainWindow::genererContratSmartPack()
{
    const SponsorRecord s = sponsorSelectionneOuPremier();
    if (s.id.isEmpty()) {
        QMessageBox::warning(this, "Aucun sponsor", "Aucun sponsor disponible.");
        return;
    }

    const int budget = m_spinBudgetPack->value();
    const QString pack = SponsorManager::packPourBudget(budget);
    const QString chemin = QFileDialog::getSaveFileName(
        this, "Enregistrer le contrat PDF", QString("contrat_%1.pdf").arg(s.id), "PDF (*.pdf)");
    if (chemin.isEmpty())
        return;

    if (m_manager.exporterContratPdf(chemin, s, budget, pack)) {
        QMessageBox::information(this, "Contrat généré",
                                 QString("Contrat PDF exporté pour %1 (%2 DT) :\n%3")
                                     .arg(s.nomEntreprise)
                                     .arg(budget)
                                     .arg(chemin));
    }
}

void MainWindow::rafraichirPortsArduino()
{
    m_comboPorts->clear();
    const auto ports = ArduinoLink::portsAvecDetails();
    for (const auto &p : ports) {
        m_comboPorts->addItem(p.label, p.portName);
        if (p.likelyArduino)
            m_comboPorts->setCurrentIndex(m_comboPorts->count() - 1);
    }
}

void MainWindow::basculerConnexionArduino()
{
    if (m_arduino->estConnecte()) {
        m_arduino->deconnecter();
        m_btnConnecterArduino->setText("CONNECTER ARDUINO");
        m_btnAffecterRfid->setEnabled(false);
        m_idEnAttenteRfid.clear();
        m_labelStatutArduino->setText("Arduino : Déconnecté");
        return;
    }

    const QString port = m_comboPorts->currentData().toString();
    if (port.isEmpty()) {
        QMessageBox::warning(this, "Port Série", "Aucun port COM détecté.");
        return;
    }

    if (m_arduino->connecter(port)) {
        m_btnConnecterArduino->setText("DÉCONNECTER");
        m_btnAffecterRfid->setEnabled(true);
        m_labelStatutArduino->setText("Arduino : Connecté (" + port + ")");
    } else {
        m_labelStatutArduino->setText("Arduino : Erreur");
        QMessageBox::warning(this, "Connexion Arduino", m_arduino->dernierErreur());
    }
}

void MainWindow::activerModeAffectationRfid()
{
    const int row = m_table->currentRow();
    if (row < 0 || row >= m_sponsors.size()) {
        QMessageBox::warning(this, "Sélection requise", "Sélectionnez d'abord une ligne sponsor dans le tableau.");
        return;
    }

    m_idEnAttenteRfid = m_sponsors[row].id;
    m_labelStatutArduino->setText("Présentez carte RFID pour " + m_idEnAttenteRfid + "...");
}

void MainWindow::surMessageArduino(const QString &ligne)
{
    if (!ligne.startsWith("RFID:", Qt::CaseInsensitive))
        return;

    const QString uid = ligne.mid(5).trimmed();
    if (uid.isEmpty())
        return;

    if (!m_idEnAttenteRfid.isEmpty()) {
        const QString cible = m_idEnAttenteRfid;
        m_idEnAttenteRfid.clear();
        if (m_manager.affecterCarteRfid(cible, uid)) {
            m_labelStatutArduino->setText(QString("RFID %1 -> %2").arg(uid, cible));
            chargerSponsors();
        }
        return;
    }

    const QString idTrouve = m_manager.trouverSponsorParRfid(uid);
    if (idTrouve.isEmpty()) {
        m_labelStatutArduino->setText("Carte inconnue : " + uid);
        return;
    }

    const QString dt = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    if (m_manager.enregistrerDateSortie(idTrouve, dt)) {
        m_labelStatutArduino->setText(QString("Sortie %1 à %2").arg(idTrouve, dt));
        chargerSponsors();
    }
}

void MainWindow::surErreurArduino(const QString &msg)
{
    m_labelStatutArduino->setText("Erreur Arduino : " + msg);
}

void MainWindow::ouvrirMetiersInnovants()
{
    MetiersDialog dlg(m_spinBudgetPack->value(), this);
    dlg.exec();
    chargerSponsors();
}
