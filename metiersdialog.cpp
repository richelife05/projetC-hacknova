#include "metiersdialog.h"
#include "contratscelle.h"
#include "signaturewidget.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

MetiersDialog::MetiersDialog(int budgetInitial, QWidget *parent)
    : QDialog(parent)
    , m_portailQR(new SponsorPortailQR(this))
{
    setWindowTitle("Métiers Innovants — QR Bons Sponsors & Pass Hybride RFID/SHA-256");
    resize(1020, 700);

    SponsorManager mgrInit;
    mgrInit.initialiserColonnesRfid();
    mgrInit.initialiserColonnesMetiers();

    if (!m_portailQR->demarrerServeur(8080)) {
        if (!m_portailQR->demarrerServeur(8081)) {
            m_portailQR->demarrerServeur(0);
        }
    }

    auto *mainLayout = new QVBoxLayout(this);
    auto *tabs = new QTabWidget(this);

    // =========================================================================
    // ONGLET 1 : MÉTIER 1 — QR Code Intelligent "Bons Sponsors & Bon Budget"
    // =========================================================================
    auto *tabQR = new QWidget(this);
    auto *layoutTabQR = new QHBoxLayout(tabQR);
    layoutTabQR->setSpacing(14);

    auto *colGaucheQR = new QVBoxLayout();

    auto *boxFiltres = new QGroupBox("Critères « Bon Sponsor & Bon Budget »", tabQR);
    auto *formFiltres = new QFormLayout(boxFiltres);

    m_comboIp = new QComboBox(boxFiltres);

    m_spinBudgetMin = new QSpinBox(boxFiltres);
    m_spinBudgetMin->setRange(0, 100000);
    m_spinBudgetMin->setSingleStep(500);
    m_spinBudgetMin->setSuffix(" DT");
    m_spinBudgetMin->setValue(qBound(0, budgetInitial, 100000));

    auto *rowPresets = new QHBoxLayout();
    auto *btnPresetTous = new QPushButton("Tous (0+)", boxFiltres);
    auto *btnPresetSilver = new QPushButton("Silver+ (2500+)", boxFiltres);
    auto *btnPresetGold = new QPushButton("Gold (5000+)", boxFiltres);
    rowPresets->addWidget(btnPresetTous);
    rowPresets->addWidget(btnPresetSilver);
    rowPresets->addWidget(btnPresetGold);

    m_spinBudgetMax = new QSpinBox(boxFiltres);
    m_spinBudgetMax->setRange(0, 500000);
    m_spinBudgetMax->setSingleStep(500);
    m_spinBudgetMax->setSpecialValueText("Sans plafond");
    m_spinBudgetMax->setSuffix(" DT");
    m_spinBudgetMax->setValue(0);

    m_spinScoreMin = new QSpinBox(boxFiltres);
    m_spinScoreMin->setRange(0, 100);
    m_spinScoreMin->setSingleStep(5);
    m_spinScoreMin->setSuffix(" / 100");
    m_spinScoreMin->setValue(50);

    m_comboPackFiltre = new QComboBox(boxFiltres);
    m_comboPackFiltre->addItems({"Tous", "Gold", "Silver", "Bronze"});

    m_chkActifsSeulement = new QCheckBox("Uniquement les sponsors Actifs", boxFiltres);
    m_chkActifsSeulement->setChecked(true);

    formFiltres->addRow("Carte Wi-Fi / IP :", m_comboIp);
    formFiltres->addRow("Budget minimum :", m_spinBudgetMin);
    formFiltres->addRow("Raccourcis budget :", rowPresets);
    formFiltres->addRow("Budget maximum :", m_spinBudgetMax);
    formFiltres->addRow("Score fiabilité min :", m_spinScoreMin);
    formFiltres->addRow("Pack ciblé :", m_comboPackFiltre);
    formFiltres->addRow("", m_chkActifsSeulement);

    m_labelResumeBudget = new QLabel(tabQR);
    m_labelResumeBudget->setWordWrap(true);
    m_labelResumeBudget->setStyleSheet("font-weight:bold; color:#38bdf8; padding:4px;");

    m_tableBonsSponsors = new QTableWidget(0, 5, tabQR);
    m_tableBonsSponsors->setHorizontalHeaderLabels({"ID", "Sponsor", "Pack", "Budget", "Score"});
    m_tableBonsSponsors->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_tableBonsSponsors->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableBonsSponsors->setSelectionBehavior(QAbstractItemView::SelectRows);

    auto *boxMix = new QGroupBox("Optimiseur de Budget Événementiel", tabQR);
    auto *layoutMix = new QVBoxLayout(boxMix);
    auto *rowMix = new QHBoxLayout();
    m_spinObjectifBudget = new QSpinBox(boxMix);
    m_spinObjectifBudget->setRange(500, 500000);
    m_spinObjectifBudget->setSingleStep(1000);
    m_spinObjectifBudget->setSuffix(" DT");
    m_spinObjectifBudget->setValue(10000);
    auto *btnCalcMix = new QPushButton("Calculer Mix Optimal", boxMix);
    rowMix->addWidget(new QLabel("Objectif :", boxMix));
    rowMix->addWidget(m_spinObjectifBudget, 1);
    rowMix->addWidget(btnCalcMix);
    m_labelResultatMix = new QLabel("Définissez un objectif budget pour obtenir la combinaison optimale.", boxMix);
    m_labelResultatMix->setWordWrap(true);
    layoutMix->addLayout(rowMix);
    layoutMix->addWidget(m_labelResultatMix);

    colGaucheQR->addWidget(boxFiltres);
    colGaucheQR->addWidget(m_labelResumeBudget);
    colGaucheQR->addWidget(m_tableBonsSponsors, 1);
    colGaucheQR->addWidget(boxMix);

    auto *boxQR = new QGroupBox("Scanner avec votre téléphone", tabQR);
    auto *colDroiteQR = new QVBoxLayout(boxQR);

    m_labelQR = new QLabel(boxQR);
    m_labelQR->setAlignment(Qt::AlignCenter);
    m_labelQR->setMinimumSize(300, 300);
    m_labelQR->setStyleSheet("background:#ffffff; border:1px solid #cbd5e1; border-radius:10px; padding:8px;");

    m_labelInfoQR = new QLabel(boxQR);
    m_labelInfoQR->setAlignment(Qt::AlignCenter);
    m_labelInfoQR->setWordWrap(true);
    m_labelInfoQR->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *btnLive = new QPushButton("QR Portail Web (Wi-Fi)", boxQR);
    auto *btnOffline = new QPushButton("QR Hors-Ligne (100% sans navigateur)", boxQR);
    auto *btnCopier = new QPushButton("Copier l'URL du Portail", boxQR);
    auto *btnOuvrirWeb = new QPushButton("Tester le Portail sur ce PC", boxQR);

    auto *labelAideReseau = new QLabel(
        "Astuce mobile : si le navigateur du téléphone n'accède pas au PC "
        "(Pare-feu Windows en profil Public ou isolation Wi-Fi), "
        "utilisez « QR Hors-Ligne » ou passez le Wi-Fi en réseau Privé.",
        boxQR);
    labelAideReseau->setWordWrap(true);
    labelAideReseau->setStyleSheet("font-size:11px; color:#94a3b8;");

    colDroiteQR->addWidget(m_labelQR, 0, Qt::AlignCenter);
    colDroiteQR->addWidget(m_labelInfoQR);
    colDroiteQR->addWidget(btnLive);
    colDroiteQR->addWidget(btnOffline);
    colDroiteQR->addWidget(btnCopier);
    colDroiteQR->addWidget(btnOuvrirWeb);
    colDroiteQR->addWidget(labelAideReseau);
    colDroiteQR->addStretch();

    layoutTabQR->addLayout(colGaucheQR, 3);
    layoutTabQR->addWidget(boxQR, 2);

    // =========================================================================
    // ONGLET 2 : MÉTIER 2 — Pass Hybride RFID + QR & Contrat Scellé SHA-256
    // =========================================================================
    auto *tabContrat = new QWidget(this);
    auto *layoutTabContrat = new QHBoxLayout(tabContrat);
    layoutTabContrat->setSpacing(14);

    auto *colGaucheContrat = new QVBoxLayout();

    auto *boxSelect = new QGroupBox("Sponsor & Engagement", tabContrat);
    auto *formContrat = new QFormLayout(boxSelect);

    auto *rowSponsor = new QHBoxLayout();
    m_comboSponsors = new QComboBox(boxSelect);
    auto *btnRafraichir = new QPushButton("Actualiser", boxSelect);
    rowSponsor->addWidget(m_comboSponsors, 1);
    rowSponsor->addWidget(btnRafraichir);

    m_spinMontantContrat = new QDoubleSpinBox(boxSelect);
    m_spinMontantContrat->setRange(0.0, 1000000.0);
    m_spinMontantContrat->setDecimals(2);
    m_spinMontantContrat->setSingleStep(500.0);
    m_spinMontantContrat->setSuffix(" DT");

    m_labelInfosRfidSponsor = new QLabel(boxSelect);
    m_labelInfosRfidSponsor->setWordWrap(true);

    formContrat->addRow("Sponsor :", rowSponsor);
    formContrat->addRow("Budget scellé :", m_spinMontantContrat);
    formContrat->addRow("Statut RFID :", m_labelInfosRfidSponsor);

    auto *boxSig = new QGroupBox("Signature manuscrite (dessinez avec la souris)", tabContrat);
    auto *layoutSig = new QVBoxLayout(boxSig);
    m_signaturePad = new SignatureWidget(boxSig);
    layoutSig->addWidget(m_signaturePad);

    auto *rowActions = new QHBoxLayout();
    auto *btnEffacer = new QPushButton("Effacer signature", tabContrat);
    auto *btnPdf = new QPushButton("Sceller SHA-256 && Générer Contrat PDF", tabContrat);
    rowActions->addWidget(btnEffacer);
    rowActions->addWidget(btnPdf);

    auto *boxHistorique = new QGroupBox("Contrats scellés enregistrés (cliquer pour afficher le QR d'authenticité)", tabContrat);
    auto *layoutHist = new QVBoxLayout(boxHistorique);
    m_tableContrats = new QTableWidget(0, 4, boxHistorique);
    m_tableContrats->setHorizontalHeaderLabels({"Sponsor", "Budget", "RFID", "SHA-256"});
    m_tableContrats->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_tableContrats->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableContrats->setSelectionBehavior(QAbstractItemView::SelectRows);
    layoutHist->addWidget(m_tableContrats);

    colGaucheContrat->addWidget(boxSelect);
    colGaucheContrat->addWidget(boxSig);
    colGaucheContrat->addLayout(rowActions);
    colGaucheContrat->addWidget(boxHistorique, 1);

    auto *boxPassQR = new QGroupBox("QR Pass Hybride / Vérification SHA-256", tabContrat);
    auto *colDroiteContrat = new QVBoxLayout(boxPassQR);

    m_labelQRPass = new QLabel(boxPassQR);
    m_labelQRPass->setAlignment(Qt::AlignCenter);
    m_labelQRPass->setMinimumSize(280, 280);
    m_labelQRPass->setStyleSheet("background:#ffffff; border:1px solid #cbd5e1; border-radius:10px; padding:8px;");

    m_labelInfoQRPass = new QLabel(boxPassQR);
    m_labelInfoQRPass->setAlignment(Qt::AlignCenter);
    m_labelInfoQRPass->setWordWrap(true);
    m_labelInfoQRPass->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto *btnVoirQRPass = new QPushButton("Afficher QR Pass Hybride du sponsor", boxPassQR);
    colDroiteContrat->addWidget(m_labelQRPass, 0, Qt::AlignCenter);
    colDroiteContrat->addWidget(m_labelInfoQRPass);
    colDroiteContrat->addWidget(btnVoirQRPass);
    colDroiteContrat->addStretch();

    layoutTabContrat->addLayout(colGaucheContrat, 3);
    layoutTabContrat->addWidget(boxPassQR, 2);

    tabs->addTab(tabQR, "1. QR Bons Sponsors & Bon Budget");
    tabs->addTab(tabContrat, "2. Pass Hybride RFID + Contrat Scellé SHA-256");
    mainLayout->addWidget(tabs);

    // Connexions Onglet 1
    connect(m_comboIp, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MetiersDialog::surIpChangee);
    connect(btnPresetTous, &QPushButton::clicked, this, [this]() { m_spinBudgetMin->setValue(0); });
    connect(btnPresetSilver, &QPushButton::clicked, this, [this]() { m_spinBudgetMin->setValue(2500); });
    connect(btnPresetGold, &QPushButton::clicked, this, [this]() { m_spinBudgetMin->setValue(5000); });

    connect(m_spinBudgetMin, QOverload<int>::of(&QSpinBox::valueChanged), this, &MetiersDialog::mettreAJourPortailQR);
    connect(m_spinBudgetMax, QOverload<int>::of(&QSpinBox::valueChanged), this, &MetiersDialog::mettreAJourPortailQR);
    connect(m_spinScoreMin, QOverload<int>::of(&QSpinBox::valueChanged), this, &MetiersDialog::mettreAJourPortailQR);
    connect(m_comboPackFiltre, &QComboBox::currentTextChanged, this, &MetiersDialog::mettreAJourPortailQR);
    connect(m_chkActifsSeulement, &QCheckBox::toggled, this, &MetiersDialog::mettreAJourPortailQR);
    connect(btnLive, &QPushButton::clicked, this, &MetiersDialog::mettreAJourPortailQR);
    connect(btnOffline, &QPushButton::clicked, this, &MetiersDialog::afficherQRHorsLigne);
    connect(btnCopier, &QPushButton::clicked, this, &MetiersDialog::copierUrlQR);
    connect(btnOuvrirWeb, &QPushButton::clicked, this, &MetiersDialog::ouvrirPortailNavigateur);
    connect(btnCalcMix, &QPushButton::clicked, this, &MetiersDialog::calculerMixBudgetCible);

    // Connexions Onglet 2
    connect(btnRafraichir, &QPushButton::clicked, this, &MetiersDialog::rafraichirDonnees);
    connect(m_comboSponsors, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MetiersDialog::surSponsorContratChange);
    connect(btnEffacer, &QPushButton::clicked, m_signaturePad, &SignatureWidget::effacer);
    connect(btnPdf, &QPushButton::clicked, this, &MetiersDialog::genererContratPDF);
    connect(btnVoirQRPass, &QPushButton::clicked, this, &MetiersDialog::afficherQRPassSponsor);
    connect(m_tableContrats, &QTableWidget::itemSelectionChanged,
            this, &MetiersDialog::afficherQRContratSelectionne);

    chargerInterfacesIp();
    rafraichirDonnees();
}

void MetiersDialog::chargerInterfacesIp()
{
    m_comboIp->clear();
    const QList<InterfaceIpOption> ips = SponsorPortailQR::listerIpsDisponibles();
    for (const InterfaceIpOption &opt : ips) {
        m_comboIp->addItem(opt.label, opt.ip);
    }
    if (ips.isEmpty()) {
        m_comboIp->addItem("Localhost — 127.0.0.1", "127.0.0.1");
    }
    m_portailQR->definirIpManuelle(m_comboIp->currentData().toString());
}

void MetiersDialog::surIpChangee(int)
{
    m_portailQR->definirIpManuelle(m_comboIp->currentData().toString());
    mettreAJourPortailQR();
    afficherQRPassSponsor();
}

CritereBudgetQR MetiersDialog::lireCriteresActuels() const
{
    CritereBudgetQR c;
    c.budgetMin = m_spinBudgetMin->value();
    c.budgetMax = m_spinBudgetMax->value();
    c.scoreMin = m_spinScoreMin->value();
    c.packFiltre = m_comboPackFiltre->currentText();
    c.actifsSeulement = m_chkActifsSeulement->isChecked();
    return c;
}

void MetiersDialog::rafraichirDonnees()
{
    chargerSponsorsDepuisSQL();
    chargerContratsDepuisSQL();
    mettreAJourPortailQR();
}

void MetiersDialog::chargerSponsorsDepuisSQL()
{
    m_sponsors.clear();
    m_comboSponsors->clear();

    SponsorManager mgr;
    m_sponsors = mgr.lister("", true);

    if (m_sponsors.isEmpty()) {
        m_comboSponsors->addItem("Aucun sponsor disponible dans Oracle");
        m_labelInfosRfidSponsor->setText("Ajoutez d'abord des sponsors dans la fenêtre principale.");
        return;
    }

    for (const SponsorRecord &s : m_sponsors) {
        m_comboSponsors->addItem(QString("%1 — %2 (%3 DT)")
                                     .arg(s.id, s.nomEntreprise)
                                     .arg(s.budgetDt, 0, 'f', 0));
    }

    surSponsorContratChange(m_comboSponsors->currentIndex());
}

void MetiersDialog::chargerContratsDepuisSQL()
{
    m_tableContrats->setRowCount(0);
    const QList<ContratScelleInfo> contrats = ContratScelle::listerContrats();
    for (const ContratScelleInfo &c : contrats) {
        const int row = m_tableContrats->rowCount();
        m_tableContrats->insertRow(row);
        m_tableContrats->setItem(row, 0, new QTableWidgetItem(c.nomEntreprise + " (" + c.idSponsor + ")"));
        m_tableContrats->setItem(row, 1, new QTableWidgetItem(QString::number(c.montant, 'f', 0) + " DT"));
        m_tableContrats->setItem(row, 2, new QTableWidgetItem(c.rfidUid.isEmpty() ? "Aucun" : c.rfidUid));
        auto *itemHash = new QTableWidgetItem(c.hashSha256.left(14) + "...");
        itemHash->setData(Qt::UserRole, c.hashSha256);
        m_tableContrats->setItem(row, 3, itemHash);
    }
}

void MetiersDialog::mettreAJourPortailQR()
{
    const CritereBudgetQR crit = lireCriteresActuels();
    QString errSql;
    const QList<BonSponsorItem> bons = SponsorPortailQR::chargerBonsSponsors(crit, &errSql);

    double totalBudget = 0.0;
    m_tableBonsSponsors->setRowCount(0);
    for (const BonSponsorItem &b : bons) {
        totalBudget += b.budgetDt;
        const int row = m_tableBonsSponsors->rowCount();
        m_tableBonsSponsors->insertRow(row);
        m_tableBonsSponsors->setItem(row, 0, new QTableWidgetItem(b.id));
        m_tableBonsSponsors->setItem(row, 1, new QTableWidgetItem(b.nom));
        m_tableBonsSponsors->setItem(row, 2, new QTableWidgetItem(b.badge));
        m_tableBonsSponsors->setItem(row, 3, new QTableWidgetItem(QString::number(b.budgetDt, 'f', 0) + " DT"));
        m_tableBonsSponsors->setItem(row, 4, new QTableWidgetItem(QString::number(b.score) + "/100"));
    }

    if (!errSql.isEmpty()) {
        m_labelResumeBudget->setText("Erreur SQL : " + errSql);
    } else {
        m_labelResumeBudget->setText(
            QString("%1 bon(s) sponsor(s) retenu(s) pour ce budget • Budget cumulé : %2 DT")
                .arg(bons.size())
                .arg(totalBudget, 0, 'f', 0));
    }

    m_urlCourante = m_portailQR->urlBonsSponsors(crit);
    const QImage qr = SponsorPortailQR::genererQRCodeImage(m_urlCourante, 280);
    m_labelQR->setPixmap(QPixmap::fromImage(qr));
    m_labelInfoQR->setText(
        QString("Serveur %1 — Scannez avec votre téléphone :\n%2")
            .arg(m_portailQR->serveurActif() ? "ACTIF" : "INACTIF", m_urlCourante));
}

void MetiersDialog::afficherQRHorsLigne()
{
    const CritereBudgetQR crit = lireCriteresActuels();
    const QString txt = SponsorPortailQR::genererTexteHorsLigne(crit, 5);
    const QImage qr = SponsorPortailQR::genererQRCodeImage(txt, 280);
    m_labelQR->setPixmap(QPixmap::fromImage(qr));
    m_labelInfoQR->setText("Mode Hors-Ligne : la caméra du téléphone affiche directement le Top 5 des bons sponsors (aucun navigateur requis).");
}

void MetiersDialog::copierUrlQR()
{
    if (m_urlCourante.isEmpty())
        return;
    QApplication::clipboard()->setText(m_urlCourante);
    QMessageBox::information(this, "URL copiée", "L'URL du portail mobile a été copiée :\n" + m_urlCourante);
}

void MetiersDialog::ouvrirPortailNavigateur()
{
    if (!m_urlCourante.isEmpty())
        QDesktopServices::openUrl(QUrl(m_urlCourante));
}

void MetiersDialog::calculerMixBudgetCible()
{
    const double objectif = m_spinObjectifBudget->value();
    const ResultatMixBudget mix = SponsorPortailQR::optimiserMixPourBudgetCible(
        objectif, m_spinScoreMin->value());

    if (mix.selection.isEmpty()) {
        m_labelResultatMix->setText("Aucun sponsor actif qualifié pour atteindre cet objectif.");
        return;
    }

    QStringList noms;
    for (const BonSponsorItem &b : mix.selection) {
        noms << QString("%1 (%2 DT)").arg(b.nom).arg(b.budgetDt, 0, 'f', 0);
    }

    const int couverture = (objectif > 0.0)
        ? qRound((mix.budgetAtteint / objectif) * 100.0)
        : 100;

    m_labelResultatMix->setText(
        QString("Mix recommandé (%1 sponsor(s), score moyen %2/100) : %3 DT / %4 DT (%5%)\n%6")
            .arg(mix.selection.size())
            .arg(mix.scoreMoyen)
            .arg(mix.budgetAtteint, 0, 'f', 0)
            .arg(objectif, 0, 'f', 0)
            .arg(couverture)
            .arg(noms.join(" + ")));
}

void MetiersDialog::surSponsorContratChange(int index)
{
    if (index < 0 || index >= m_sponsors.size())
        return;

    const SponsorRecord &s = m_sponsors[index];
    m_spinMontantContrat->setValue(s.budgetDt);

    const QString rfid = s.rfidUid.trimmed().isEmpty()
        ? QString("Aucune carte RFID affectée")
        : QString("Carte liée : %1%2")
              .arg(s.rfidUid,
                   s.dateSortie.isEmpty() ? QString() : QString(" (Sortie : ") + s.dateSortie + ")");
    m_labelInfosRfidSponsor->setText(rfid);

    afficherQRPassSponsor();
}

void MetiersDialog::afficherQRPassSponsor()
{
    const int idx = m_comboSponsors->currentIndex();
    if (idx < 0 || idx >= m_sponsors.size())
        return;

    const SponsorRecord &s = m_sponsors[idx];
    const QString urlPass = m_portailQR->urlPassSponsor(s.id);
    m_labelQRPass->setPixmap(QPixmap::fromImage(SponsorPortailQR::genererQRCodeImage(urlPass, 260)));
    m_labelInfoQRPass->setText(
        QString("QR Pass Hybride RFID+Web de %1 :\n%2").arg(s.nomEntreprise, urlPass));
}

void MetiersDialog::genererContratPDF()
{
    const int idx = m_comboSponsors->currentIndex();
    if (idx < 0 || idx >= m_sponsors.size()) {
        QMessageBox::warning(this, "Aucun sponsor", "Aucun sponsor valide sélectionné.");
        return;
    }
    if (m_signaturePad->estVide()) {
        QMessageBox::warning(this, "Signature requise",
                             "Veuillez signer dans le cadre avant de générer le contrat scellé.");
        return;
    }

    const SponsorRecord &s = m_sponsors[idx];
    const QString nomDefaut = QString("contrat_%1.pdf").arg(s.id);
    const QString chemin = QFileDialog::getSaveFileName(
        this, "Enregistrer le contrat scellé", nomDefaut, "PDF (*.pdf)");
    if (chemin.isEmpty())
        return;

    QString hash;
    QString errSql;
    if (ContratScelle::scellerEtExporterPDF(s,
                                            m_spinMontantContrat->value(),
                                            m_signaturePad->imageSignature(),
                                            *m_portailQR,
                                            chemin,
                                            hash,
                                            &errSql)) {
        chargerContratsDepuisSQL();

        const QString urlVerif = m_portailQR->urlVerificationContrat(hash);
        m_labelQRPass->setPixmap(QPixmap::fromImage(SponsorPortailQR::genererQRCodeImage(urlVerif, 260)));
        m_labelInfoQRPass->setText(
            QString("QR Vérification SHA-256 (%1...) :\n%2").arg(hash.left(12), urlVerif));

        QMessageBox::information(
            this, "Contrat Scellé",
            QString("Contrat PDF généré et scellé dans Oracle !\nSHA-256 : %1\n\nScannez le QR affiché pour vérifier en direct sur smartphone.")
                .arg(hash.left(20) + "..."));
    } else {
        QMessageBox::critical(this, "Erreur SQL",
                              "Impossible d'enregistrer le sceau SHA-256 :\n" + errSql);
    }
}

void MetiersDialog::afficherQRContratSelectionne()
{
    const int row = m_tableContrats->currentRow();
    if (row < 0)
        return;
    QTableWidgetItem *itemHash = m_tableContrats->item(row, 3);
    if (!itemHash)
        return;

    const QString hash = itemHash->data(Qt::UserRole).toString();
    if (hash.isEmpty())
        return;

    const QString urlVerif = m_portailQR->urlVerificationContrat(hash);
    m_labelQRPass->setPixmap(QPixmap::fromImage(SponsorPortailQR::genererQRCodeImage(urlVerif, 260)));
    m_labelInfoQRPass->setText(
        QString("QR Vérification SHA-256 (%1...) :\n%2").arg(hash.left(12), urlVerif));
}
