#include "salle.h"
#include "ui_salle.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QDebug>
#include <QFile>
#include <QFileDialog>
#include <QTextStream>
#include <QDateTime>
#include <QDate>
#include <QDateEdit>
#include <QPrinter>
#include <QTextDocument>
#include <QRegularExpression>
#include <QSet>
#include <QPageLayout>
#include <QPagedPaintDevice>
#include <QAbstractTextDocumentLayout>
#include <QMouseEvent>
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

#include <QPushButton>
#include <QStackedWidget>
#include <QMessageBox>
#include <QDialog>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QTextBrowser>
#include <QScrollArea>
#include <QScrollBar>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QLineEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QFrame>
#include <QColor>
#include <QPainter>
#include <QMap>
#include <QTimer>
#include <QGroupBox>
#include <QApplication>
#include <QStyle>

// ==============================================================================
// SECTION 0 : OUTILS INTERNES (NAMESPACE ANONYME)
// ==============================================================================
namespace {

QSqlDatabase dbHacknova()
{
    QSqlDatabase db = QSqlDatabase::database("hacknova_connection", false);
    if (db.isValid() && !db.isOpen()) {
        if (!db.open()) {
            qDebug() << "Reouverture Oracle echouee :" << db.lastError().text();
        }
    }
    return db;
}

QString sqlStr(const QVariant &v)
{
    return v.isNull() ? QString() : v.toString().trimmed();
}

QString normaliserDisponibilite(const QString &brute)
{
    const QString v = brute.trimmed();
    if (v.compare("Disponible", Qt::CaseInsensitive) == 0) return "Disponible";
    if (v.compare("Indisponible", Qt::CaseInsensitive) == 0) return "Indisponible";
    if (v.compare("Occupee", Qt::CaseInsensitive) == 0 ||
        v.compare("Occupée", Qt::CaseInsensitive) == 0) return "Indisponible";
    if (v.compare("Maintenance", Qt::CaseInsensitive) == 0) return "Indisponible";
    return "Disponible";
}

namespace Palette {
const QString fond       = "#0B0F1A";
const QString carte      = "#111827";
const QString carteAlt   = "#1E293B";
const QString bordure    = "#334155";
const QString texte      = "#F1F5F9";
const QString texteMuted = "#94A3B8";
const QString texteDim   = "#64748B";
const QString accent     = "#4338CA";
const QString accentGlow = "#818CF8";
const QString accentDark = "#1E1B4B";
const QString succes     = "#10B981";
const QString succesDark = "#059669";
const QString danger     = "#EF4444";
const QString dangerDark = "#DC2626";
const QString warning    = "#F59E0B";
}

void parserNomSalle(const QString &nom, QString &bloc, int &etage, int &numero)
{
    const QStringList parts = nom.split("-");
    if (parts.size() == 3) {
        bloc   = parts[0];
        etage  = parts[1].toInt();
        numero = parts[2].toInt();
    } else {
        bloc.clear();
        etage  = 1;
        numero = 1;
    }
}

QStringList parserListeVirgule(const QString &brut)
{
    QStringList res;
    const QStringList parts = brut.split(QRegularExpression("[,;\\n]+"), Qt::SkipEmptyParts);
    for (const QString &p : std::as_const(parts)) {
        const QString clean = p.trimmed();
        if (!clean.isEmpty() && !res.contains(clean, Qt::CaseInsensitive)) {
            res.append(clean);
        }
    }
    return res;
}

QString construireEmbedHtml(const QString &accentHex,
                            const QString &badgeTexte,
                            const QString &titre,
                            const QString &sousTitre,
                            const QString &corpsHtml,
                            const QString &engagementHtml = QString(),
                            const QString &piedHtml = QString())
{
    QString html = QString(
                       "<div style='background-color:#151D2E;border:1px solid #2A3852;"
                       "border-left:4px solid %1;border-radius:10px;padding:12px 15px;'>"
                       "<div style='margin-bottom:6px;'>"
                       "<span style='background-color:%1;color:#FFFFFF;font-size:9px;font-weight:900;"
                       "letter-spacing:0.8px;padding:2px 8px;border-radius:4px;'>%2</span>"
                       "</div>"
                       "<div style='color:#F8FAFC;font-size:13px;font-weight:800;margin-bottom:3px;'>%3</div>")
                       .arg(accentHex, badgeTexte.toHtmlEscaped(), titre.toHtmlEscaped());

    if (!sousTitre.isEmpty()) {
        html += QString("<div style='color:#94A3B8;font-size:11px;margin-bottom:8px;'>%1</div>")
        .arg(sousTitre.toHtmlEscaped());
    }

    html += QString("<div style='color:#E2E8F0;font-size:12px;line-height:1.45;'>%1</div>")
                .arg(corpsHtml);

    if (!engagementHtml.isEmpty()) {
        html += QString(
                    "<div style='margin-top:9px;padding-top:8px;border-top:1px solid #26334A;"
                    "color:#A5B4FC;font-size:11px;font-style:italic;'>%1</div>")
                    .arg(engagementHtml);
    }

    if (!piedHtml.isEmpty()) {
        html += QString(
                    "<div style='margin-top:7px;color:#64748B;font-size:10px;'>%1</div>")
                    .arg(piedHtml);
    }

    html += "</div>";
    return html;
}

QFrame *creerCarteEmbed(QWidget *parent,
                        const QString &accentHex,
                        const QString &badgeTexte,
                        const QString &titre,
                        const QString &sousTitre,
                        const QString &corpsHtml,
                        const QString &engagementHtml = QString(),
                        const QString &piedHtml = QString())
{
    auto *card = new QFrame(parent);
    card->setStyleSheet(QString(
                            "QFrame { background-color:#151D2E; border:1px solid #2A3852;"
                            "border-left:4px solid %1; border-radius:10px; }")
                            .arg(accentHex));

    auto *lay = new QVBoxLayout(card);
    lay->setContentsMargins(14, 11, 14, 11);
    lay->setSpacing(4);

    auto *topRow = new QHBoxLayout;
    auto *badge = new QLabel(badgeTexte.toUpper(), card);
    badge->setStyleSheet(QString(
                             "background-color:%1; color:#FFFFFF; font-size:9px; font-weight:900;"
                             "letter-spacing:0.8px; padding:3px 8px; border-radius:4px; border:none;")
                             .arg(accentHex));
    topRow->addWidget(badge, 0, Qt::AlignLeft);

    if (!sousTitre.isEmpty()) {
        auto *sub = new QLabel(sousTitre, card);
        sub->setStyleSheet("color:#94A3B8; font-size:10px; font-weight:600; border:none; background:transparent;");
        topRow->addStretch();
        topRow->addWidget(sub);
    }
    lay->addLayout(topRow);

    auto *lblTitle = new QLabel(titre, card);
    lblTitle->setStyleSheet("color:#F8FAFC; font-size:13px; font-weight:800; border:none; background:transparent;");
    lblTitle->setWordWrap(true);
    lay->addWidget(lblTitle);

    auto *lblBody = new QLabel(corpsHtml, card);
    lblBody->setTextFormat(Qt::RichText);
    lblBody->setStyleSheet("color:#E2E8F0; font-size:12px; border:none; background:transparent;");
    lblBody->setWordWrap(true);
    lay->addWidget(lblBody);

    if (!engagementHtml.isEmpty()) {
        auto *line = new QFrame(card);
        line->setFrameShape(QFrame::HLine);
        line->setStyleSheet("background-color:#26334A; max-height:1px; border:none; margin:3px 0;");
        lay->addWidget(line);

        auto *lblEng = new QLabel(engagementHtml, card);
        lblEng->setTextFormat(Qt::RichText);
        lblEng->setStyleSheet("color:#A5B4FC; font-size:11px; font-style:italic; border:none; background:transparent;");
        lblEng->setWordWrap(true);
        lay->addWidget(lblEng);
    }

    if (!piedHtml.isEmpty()) {
        auto *lblFoot = new QLabel(piedHtml, card);
        lblFoot->setTextFormat(Qt::RichText);
        lblFoot->setStyleSheet("color:#64748B; font-size:10px; border:none; background:transparent;");
        lblFoot->setWordWrap(true);
        lay->addWidget(lblFoot);
    }

    return card;
}

} // namespace

// ==============================================================================
// SECTION 1 : STYLES GLOBAUX & COMPOSANTS VISUELS
// ==============================================================================

QString salle::styleBouton(const QString &couleur, const QString &hover,
                           const QString &texte)
{
    return QString(
               "QPushButton { background-color:%1; %2 border:none; border-radius:8px;"
               " font-weight:800; font-size:11px; padding:0 14px; min-height:34px; }"
               "QPushButton:hover { background-color:%3; }"
               "QPushButton:pressed { padding-top:2px; }")
        .arg(couleur, texte, hover);
}

QString salle::styleCarte()
{
    return QString("QFrame { background-color:%1; border:1px solid %2; border-radius:12px; }")
    .arg(Palette::carte, Palette::bordure);
}

QString salle::styleChamp()
{
    return QString("background-color:%1; color:%2; border:1px solid %3;"
                   "border-radius:8px; padding:0 10px; min-height:34px;")
        .arg(Palette::carteAlt, Palette::texte, Palette::bordure);
}

QString salle::styleTitreSection()
{
    return QString("color:%1; font-weight:800; font-size:13px;").arg(Palette::accentGlow);
}

// ==============================================================================
// SECTION 2 : CONSTRUCTEUR & DESTRUCTEUR
// ==============================================================================

salle::salle(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::salle)
{
    ui->setupUi(this);

    QSqlDatabase db;
    if (QSqlDatabase::contains("hacknova_connection")) {
        db = QSqlDatabase::database("hacknova_connection");
    } else {
        db = QSqlDatabase::addDatabase("QODBC", "hacknova_connection");
        db.setDatabaseName("HACKNOVA");
        db.setUserName("rayen");
        db.setPassword("rayen");
    }

    if (!db.isOpen()) {
        if (db.open()) {
            qDebug() << "Connexion Oracle reussie.";
        } else {
            signalerErreurSQL("Connexion initiale a Oracle", db.lastError(), this);
        }
    }

    if (ui->comboBoxSalleType && ui->lineEditSalleTypeAutre) {
        QObject::connect(ui->comboBoxSalleType, &QComboBox::currentTextChanged,
                         this, [this](const QString &text) {
                             const bool isAutre = (text.compare("Autre", Qt::CaseInsensitive) == 0);
                             ui->lineEditSalleTypeAutre->setVisible(isAutre);
                             if (isAutre) ui->lineEditSalleTypeAutre->setFocus();
                         });
    }

    ui->stackedWidget->setCurrentIndex(0);

    configurerSelecteursEtageEtNumero();
    organiserPageSalles();
    appliquerThemeSombre();
    connecterLogin();
    connecterNavigation();
    connecterChatbot();
    connecterActions();

    rafraichirSallesEtStats();
}

salle::~salle()
{
    if (m_debounceRechercheSalle) {
        m_debounceRechercheSalle->stop();
    }

    if (QSqlDatabase::contains("hacknova_connection")) {
        {
            QSqlDatabase db = QSqlDatabase::database("hacknova_connection", false);
            if (db.isOpen()) db.close();
        }
        QSqlDatabase::removeDatabase("hacknova_connection");
    }
    delete ui;
}

// ==============================================================================
// SECTION 3 : INITIALISATION & ORGANISATION DE LA PAGE SALLES
// ==============================================================================

void salle::configurerSelecteursEtageEtNumero()
{
    if (!ui->cardFormSalles) return;

    if (ui->labelSalleID) {
        ui->labelSalleID->setGeometry(20, 40, 115, 16);
    }
    if (ui->lineEditSalleID) {
        ui->lineEditSalleID->setGeometry(20, 58, 100, 34);
    }

    if (ui->labelSalleBloc) {
        ui->labelSalleBloc->setGeometry(132, 40, 75, 16);
    }
    if (ui->comboBoxSalleBloc) {
        ui->comboBoxSalleBloc->setGeometry(132, 58, 76, 34);
    }

    if (ui->labelSalleEtage) {
        ui->labelSalleEtage->setText("ETAGE");
        ui->labelSalleEtage->setGeometry(220, 40, 96, 16);
    }
    if (ui->spinBoxSalleEtage && !m_comboEtageForm) {
        ui->spinBoxSalleEtage->hide();
        ui->spinBoxSalleEtage->setEnabled(false);

        m_comboEtageForm = new QComboBox(ui->cardFormSalles);
        m_comboEtageForm->setGeometry(220, 58, 96, 34);
        for (int e = 1; e <= LimitesSalle::ETAGES_MAX; ++e) {
            m_comboEtageForm->addItem(QString("Étage %1").arg(e), e);
        }
        m_comboEtageForm->setCurrentIndex(0);
        m_comboEtageForm->setStyleSheet(styleChamp());
    }

    if (ui->labelSalleNumero) {
        ui->labelSalleNumero->setText("N° SALLE");
        ui->labelSalleNumero->setGeometry(328, 40, 96, 16);
    }
    if (ui->spinBoxSalleNumero && !m_comboNumeroForm) {
        ui->spinBoxSalleNumero->hide();
        ui->spinBoxSalleNumero->setEnabled(false);

        m_comboNumeroForm = new QComboBox(ui->cardFormSalles);
        m_comboNumeroForm->setGeometry(328, 58, 96, 34);
        for (int n = 1; n <= LimitesSalle::SALLES_PAR_ETAGE; ++n) {
            const QString code = QString("%1").arg(n, 2, 10, QChar('0'));
            m_comboNumeroForm->addItem(QString("N° %1").arg(code), n);
        }
        m_comboNumeroForm->setCurrentIndex(0);
        m_comboNumeroForm->setStyleSheet(styleChamp());
    }

    if (ui->labelSalleCapacite) {
        ui->labelSalleCapacite->setGeometry(436, 40, 100, 16);
    }
    if (ui->spinBoxSalleCapacite) {
        ui->spinBoxSalleCapacite->setGeometry(436, 58, 100, 34);
    }

    if (ui->labelSalleType) {
        ui->labelSalleType->setGeometry(548, 40, 140, 16);
    }
    if (ui->comboBoxSalleType) {
        ui->comboBoxSalleType->setGeometry(548, 58, 142, 34);
    }
    if (ui->lineEditSalleTypeAutre) {
        ui->lineEditSalleTypeAutre->setGeometry(548, 98, 142, 34);
    }

    if (ui->labelSalleDispo) {
        ui->labelSalleDispo->setText("DISPONIBILITE");
        ui->labelSalleDispo->setGeometry(702, 40, 130, 16);
    }
    if (ui->comboBoxSalleDispo) {
        ui->comboBoxSalleDispo->clear();
        ui->comboBoxSalleDispo->addItem("Disponible", "Disponible");
        ui->comboBoxSalleDispo->addItem("Indisponible", "Indisponible");
        ui->comboBoxSalleDispo->setCurrentIndex(0);
        ui->comboBoxSalleDispo->setGeometry(702, 58, 132, 34);
        m_dernierIndexDispoForm = 0;

        QObject::connect(ui->comboBoxSalleDispo,
                         QOverload<int>::of(&QComboBox::currentIndexChanged),
                         this, &salle::onChoixDisponibiliteFormChange);
    }

    if (ui->btnAjouterSalle) {
        ui->btnAjouterSalle->setGeometry(848, 58, 112, 34);
    }
    if (ui->btnAnnuler) {
        ui->btnAnnuler->setGeometry(848, 98, 112, 34);
    }
}

void salle::onChoixDisponibiliteFormChange(int index)
{
    if (!ui->comboBoxSalleDispo || index < 0) return;
    if (index == m_dernierIndexDispoForm) return;

    const QString choix = ui->comboBoxSalleDispo->itemData(index).toString();
    if (choix == "Indisponible") {
        const auto rep = QMessageBox::question(
            this,
            "Confirmation de disponibilite",
            "Vous avez choisi 'Indisponible' pour cette salle.\nEtes-vous sur de vouloir marquer la salle comme Indisponible ?",
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);

        if (rep != QMessageBox::Yes) {
            QSignalBlocker blocker(ui->comboBoxSalleDispo);
            ui->comboBoxSalleDispo->setCurrentIndex(0);
            m_dernierIndexDispoForm = 0;
            return;
        }
    }
    m_dernierIndexDispoForm = index;
}

void salle::organiserPageSalles()
{
    if (!ui->scrollSallesContent) return;
    auto *parent = ui->scrollSallesContent;
    parent->setMinimumSize(1440, 1080);
    if (ui->scrollSalles) {
        ui->scrollSalles->setWidgetResizable(true);
    }

    if (ui->labelTitleSalles) {
        ui->labelTitleSalles->setGeometry(10, 90, 430, 30);
    }

    if (!m_btnHistoriqueGlobal) {
        m_btnHistoriqueGlobal = new QPushButton("Historique", parent);
        m_btnHistoriqueGlobal->setGeometry(445, 92, 165, 36);
        m_btnHistoriqueGlobal->setCursor(Qt::PointingHandCursor);
        m_btnHistoriqueGlobal->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
        QObject::connect(m_btnHistoriqueGlobal, &QPushButton::clicked,
                         this, &salle::ouvrirCentreHistoriqueSalles);
    }

    if (!m_btnMetierAffectation) {
        m_btnMetierAffectation = new QPushButton("Affectation", parent);
        m_btnMetierAffectation->setGeometry(620, 92, 220, 36);
        m_btnMetierAffectation->setCursor(Qt::PointingHandCursor);
        m_btnMetierAffectation->setStyleSheet(styleBouton(Palette::accentDark, Palette::accent));
        QObject::connect(m_btnMetierAffectation, &QPushButton::clicked,
                         this, &salle::ouvrirEspaceMetierAffectation);
    }

    if (ui->lineEdit_2) {
        ui->lineEdit_2->setGeometry(10, 325, 310, 38);
        ui->lineEdit_2->setPlaceholderText("Recherche par ID, nom ou type...");
    }
    if (ui->btnRechercherSalle) {
        ui->btnRechercherSalle->setGeometry(330, 328, 120, 34);
    }

    if (!m_comboChampTri) {
        m_comboChampTri = new QComboBox(parent);
        m_comboChampTri->setGeometry(460, 328, 155, 34);
        m_comboChampTri->addItem("ID Salle", "ID");
        m_comboChampTri->addItem("Nom Salle", "NOM");
        m_comboChampTri->addItem("Capacite", "CAPACITE");
        m_comboChampTri->addItem("Type", "TYPE");
        m_comboChampTri->addItem("Disponibilite", "DISPONIBILITE");
        m_comboChampTri->setStyleSheet(styleChamp());
        QObject::connect(m_comboChampTri, &QComboBox::currentIndexChanged,
                         this, &salle::onTriRapideChange);
    }

    if (!m_comboSensTri) {
        m_comboSensTri = new QComboBox(parent);
        m_comboSensTri->setGeometry(623, 328, 175, 34);
        m_comboSensTri->addItem("Croissant (ASC)", true);
        m_comboSensTri->addItem("Decroissant (DESC)", false);
        m_comboSensTri->setStyleSheet(styleChamp());
        QObject::connect(m_comboSensTri, &QComboBox::currentIndexChanged,
                         this, &salle::onTriRapideChange);
    }

    if (ui->btnTrierSalle) {
        ui->btnTrierSalle->hide();
        ui->btnTrierSalle->setEnabled(false);
    }

    if (ui->btnExporterSalle) {
        ui->btnExporterSalle->setGeometry(808, 328, 130, 34);
    }

    if (ui->cardTableSalles) {
        ui->cardTableSalles->setGeometry(10, 385, 981, 470);
    }
    if (ui->tableSalles) {
        ui->tableSalles->setGeometry(15, 40, 951, 415);
    }

    if (ui->sallesPage_cardStats) {
        ui->sallesPage_cardStats->setGeometry(1000, 155, 412, 700);
        if (ui->sallesPage_labelStatutPie) ui->sallesPage_labelStatutPie->hide();
        if (ui->sallesPage_labelRoleBar)   ui->sallesPage_labelRoleBar->hide();

        if (!m_lblStatsResume) {
            m_lblStatsResume = new QLabel(ui->sallesPage_cardStats);
            m_lblStatsResume->setGeometry(16, 36, 380, 82);
            m_lblStatsResume->setWordWrap(true);
            m_lblStatsResume->setTextFormat(Qt::RichText);
        }
        if (!m_lblCamembertStats) {
            m_lblCamembertStats = new QLabel(ui->sallesPage_cardStats);
            m_lblCamembertStats->setGeometry(16, 126, 380, 270);
            m_lblCamembertStats->setMouseTracking(true);
            m_lblCamembertStats->installEventFilter(this);
        }
        if (!m_lblBarVerticale) {
            m_lblBarVerticale = new QLabel(ui->sallesPage_cardStats);
            m_lblBarVerticale->setGeometry(16, 406, 380, 280);
        }

        if (!m_navFlottanteStats) {
            m_navFlottanteStats = new QFrame(ui->sallesPage_cardStats);
            m_navFlottanteStats->setObjectName("navFlottanteStats");
            m_navFlottanteStats->setStyleSheet(
                "QFrame#navFlottanteStats {"
                "  background-color:#0F172A;"
                "  border:1px solid #818CF8;"
                "  border-radius:8px;"
                "}"
                "QLabel {"
                "  background:transparent;"
                "  border:none;"
                "  color:#F8FAFC;"
                "  font-size:10px;"
                "  font-weight:700;"
                "}"
                );
            auto *navLay = new QHBoxLayout(m_navFlottanteStats);
            navLay->setContentsMargins(10, 5, 10, 5);
            navLay->setSpacing(0);

            m_lblNavFlottante = new QLabel(m_navFlottanteStats);
            m_lblNavFlottante->setTextFormat(Qt::RichText);
            navLay->addWidget(m_lblNavFlottante);

            m_navFlottanteStats->adjustSize();
            m_navFlottanteStats->hide();
        }
    }

    if (!m_frameBottomDashboard) {
        m_frameBottomDashboard = new QFrame(parent);
        m_frameBottomDashboard->setGeometry(10, 868, 1402, 74);
        m_frameBottomDashboard->setStyleSheet(styleCarte());

        auto *hl = new QHBoxLayout(m_frameBottomDashboard);
        hl->setContentsMargins(18, 10, 18, 10);
        hl->setSpacing(18);

        auto makeIndic = [&](const QString &titre, const QString &couleur) -> QLabel* {
            auto *lbl = new QLabel(m_frameBottomDashboard);
            lbl->setTextFormat(Qt::RichText);
            lbl->setStyleSheet(QString(
                                   "background:%1; border:1px solid %2; border-radius:8px; padding:6px 12px; color:%3;")
                                   .arg(Palette::carteAlt, Palette::bordure, couleur));
            lbl->setText(QString("<b>%1 :</b> --").arg(titre));
            hl->addWidget(lbl, 1);
            return lbl;
        };

        m_lblDashTotal  = makeIndic("Total salles", Palette::accentGlow);
        m_lblDashDispo  = makeIndic("Disponibles", Palette::succes);
        m_lblDashOccupe = makeIndic("Indisponibles", Palette::danger);
        m_lblDashTaux   = makeIndic("Taux dispo", Palette::warning);
        m_lblDashMaj    = makeIndic("Derniere MAJ", Palette::texteMuted);
    }

    if (ui->labelFooterSalles) {
        ui->labelFooterSalles->setGeometry(14, 950, 1200, 22);
    }
}

bool salle::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_lblCamembertStats && m_lblCamembertStats && m_navFlottanteStats) {
        if (event->type() == QEvent::MouseMove) {
            auto *me = static_cast<QMouseEvent *>(event);
            mettreAJourNavFlottanteStats(me->pos());
        } else if (event->type() == QEvent::Leave) {
            m_navFlottanteStats->hide();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void salle::mettreAJourNavFlottanteStats(const QPoint &posDansCamembert)
{
    if (!m_lblCamembertStats || !m_navFlottanteStats || !m_lblNavFlottante) return;

    const double pctDispo  = (m_statsTotal > 0) ? (100.0 * m_statsDispo  / m_statsTotal) : 0.0;
    const double pctOccupe = (m_statsTotal > 0) ? (100.0 * m_statsOccupe / m_statsTotal) : 0.0;

    const double dx = posDansCamembert.x() - 108.0;
    const double dy = posDansCamembert.y() - 126.0;
    const double dist = std::hypot(dx, dy);

    QString focusHtml;
    if (m_statsTotal <= 0) {
        focusHtml = "Aucune salle en base";
    } else if (dist <= 92.0) {
        double angleDeg = std::atan2(-dy, dx) * 180.0 / M_PI;
        if (angleDeg < 0.0) angleDeg += 360.0;
        const double cwFromTop = std::fmod(90.0 - angleDeg + 360.0, 360.0);
        const double partDispoDeg = 360.0 * (double(m_statsDispo) / m_statsTotal);

        if (cwFromTop <= partDispoDeg) {
            focusHtml = QString("<span style='color:#34D399;'>Disponible : %1/%2 (%3%)</span>")
            .arg(m_statsDispo).arg(m_statsTotal).arg(pctDispo, 0, 'f', 1);
        } else {
            focusHtml = QString("<span style='color:#F87171;'>Indisponible : %1/%2 (%3%)</span>")
            .arg(m_statsOccupe).arg(m_statsTotal).arg(pctOccupe, 0, 'f', 1);
        }
    } else {
        focusHtml = QString("<span style='color:#34D399;'>Dispo %1%</span> · "
                            "<span style='color:#F87171;'>Indispo %2%</span> · Cap %3")
                        .arg(pctDispo, 0, 'f', 1)
                        .arg(pctOccupe, 0, 'f', 1)
                        .arg(m_statsCapTotale);
    }

    m_lblNavFlottante->setText(focusHtml);
    m_navFlottanteStats->adjustSize();

    const int baseY = m_lblCamembertStats->y() + 216;
    const int maxY  = (ui->sallesPage_cardStats ? ui->sallesPage_cardStats->height() : 700)
                     - m_navFlottanteStats->height() - 6;
    const int navY  = qBound(baseY, baseY, maxY);

    const int cursorXInCard = m_lblCamembertStats->x() + posDansCamembert.x();
    const int maxX = (ui->sallesPage_cardStats ? ui->sallesPage_cardStats->width() : 412)
                     - m_navFlottanteStats->width() - 8;
    const int navX = qBound(8, cursorXInCard - m_navFlottanteStats->width() / 2, maxX);

    m_navFlottanteStats->move(navX, navY);
    m_navFlottanteStats->show();
    m_navFlottanteStats->raise();
}

void salle::connecterActions()
{
    if (ui->btnAjouterSalle) {
        QObject::connect(ui->btnAjouterSalle, &QPushButton::clicked,
                         this, &salle::onAjouterSalle);
    }
    if (ui->btnAnnuler) {
        QObject::connect(ui->btnAnnuler, &QPushButton::clicked,
                         this, &salle::onAnnulerSalle);
    }
    if (ui->btnRechercherSalle) {
        QObject::connect(ui->btnRechercherSalle, &QPushButton::clicked,
                         this, &salle::onRechercherSalle);
    }
    if (ui->btnExporterSalle) {
        QObject::connect(ui->btnExporterSalle, &QPushButton::clicked,
                         this, &salle::ouvrirDialogueExport);
    }

    if (ui->lineEdit_2) {
        QObject::connect(ui->lineEdit_2, &QLineEdit::returnPressed,
                         this, &salle::onRechercherSalle);

        if (!m_debounceRechercheSalle) {
            m_debounceRechercheSalle = new QTimer(this);
            m_debounceRechercheSalle->setSingleShot(true);
            m_debounceRechercheSalle->setInterval(180);
            QObject::connect(m_debounceRechercheSalle, &QTimer::timeout,
                             this, &salle::onRechercheDynamiqueSalle);
        }
        QObject::connect(ui->lineEdit_2, &QLineEdit::textChanged,
                         this, [this](const QString &) {
                             if (m_debounceRechercheSalle) {
                                 m_debounceRechercheSalle->start();
                             }
                         });
    }
}

// ==============================================================================
// SECTION 4 : RECHERCHE (MANUELLE & DYNAMIQUE SQL)
// ==============================================================================

QVector<Salle> salle::rechercherSallesSQL(const QString &terme, const CriteresTri &tri) const
{
    QVector<Salle> trouvees;
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) {
        signalerErreurSQL("Recherche SQL des salles", db.lastError());
        return trouvees;
    }

    QString sql = "SELECT ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, DATE_AJOUT, DATE_MODIF "
                  "FROM SALLE "
                  "WHERE TO_CHAR(ID_SALLE) LIKE :terme "
                  "   OR UPPER(NOM_SALLE) LIKE UPPER(:terme) "
                  "   OR UPPER(TYPE_SALLE) LIKE UPPER(:terme) ";
    sql += clauseOrderBySecurisee(tri);

    QSqlQuery q(db);
    q.prepare(sql);
    q.bindValue(":terme", "%" + terme.trimmed() + "%", QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Execution recherche SALLE", q.lastError());
        return trouvees;
    }

    while (q.next()) {
        Salle s;
        s.id            = q.value(0).toLongLong();
        s.nom           = sqlStr(q.value(1));
        s.capacite      = q.value(2).toInt();
        s.type          = sqlStr(q.value(3));
        s.disponibilite = sqlStr(q.value(4));
        if (!q.value(5).isNull()) s.dateAjout = q.value(5).toDateTime();
        if (!q.value(6).isNull()) s.dateModif = q.value(6).toDateTime();
        parserNomSalle(s.nom, s.bloc, s.etage, s.numeroSalle);
        calculerDisponibiliteAutomatique(s);
        trouvees.append(s);
    }

    return trouvees;
}

void salle::onRechercherSalle()
{
    if (!ui->lineEdit_2 || !ui->tableSalles) return;

    const QString terme = ui->lineEdit_2->text().trimmed();
    if (terme.isEmpty()) {
        rafraichirSallesEtStats();
        return;
    }

    const QVector<Salle> trouvees = rechercherSallesSQL(terme, m_triCourant);

    viderTableSalles();
    int row = 0;
    for (const Salle &s : trouvees) {
        insererLigneSalle(row++, s);
    }

    if (trouvees.isEmpty()) {
        QMessageBox::information(this, "Recherche",
                                 QString("Aucune salle ne correspond a « %1 ».").arg(terme));
    }
    ui->tableSalles->setSortingEnabled(true);
}

void salle::onRechercheDynamiqueSalle()
{
    if (!ui->lineEdit_2 || !ui->tableSalles) return;

    const QString terme = ui->lineEdit_2->text().trimmed();
    if (terme.isEmpty()) {
        rafraichirSallesEtStats();
        return;
    }

    const QVector<Salle> trouvees = rechercherSallesSQL(terme, m_triCourant);

    viderTableSalles();
    int row = 0;
    for (const Salle &s : trouvees) {
        insererLigneSalle(row++, s);
    }

    ui->tableSalles->setSortingEnabled(true);
    dessinerStatistiquesSalles();
    mettreAJourTableauDeBordBas();
}

// ==============================================================================
// SECTION 5 : TRI (CLAUSE ORDER BY SÉCURISÉE & TRI RAPIDE)
// ==============================================================================

QString salle::clauseOrderBySecurisee(const CriteresTri &c) const
{
    const QString sens  = c.ordreCroissant ? "ASC" : "DESC";
    const QString champ = c.champTri.trimmed().toUpper();

    if (champ == "NOM")           return QString("ORDER BY NOM_SALLE %1, ID_SALLE ASC").arg(sens);
    if (champ == "CAPACITE")      return QString("ORDER BY CAPACITE %1, ID_SALLE ASC").arg(sens);
    if (champ == "TYPE")          return QString("ORDER BY TYPE_SALLE %1, ID_SALLE ASC").arg(sens);
    if (champ == "DISPONIBILITE") return QString("ORDER BY DISPONIBILITE %1, ID_SALLE ASC").arg(sens);

    return QString("ORDER BY ID_SALLE %1").arg(sens);
}

void salle::onTriRapideChange()
{
    if (m_comboChampTri) {
        m_triCourant.champTri = m_comboChampTri->currentData().toString();
    }
    if (m_comboSensTri) {
        m_triCourant.ordreCroissant = m_comboSensTri->currentData().toBool();
    }

    if (ui->lineEdit_2 && !ui->lineEdit_2->text().trimmed().isEmpty()) {
        onRechercheDynamiqueSalle();
    } else {
        remplirTableSalles();
    }
}

// ==============================================================================
// SECTION 6 : FILTRAGE SQL (CAPACITÉ MIN/MAX, NOM/ID/TYPE)
// ==============================================================================

QVector<Salle> salle::chargerSallesFiltrees(const CriteresTri &c) const
{
    QVector<Salle> resultat;
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) {
        signalerErreurSQL("Chargement filtre des salles", db.lastError());
        return resultat;
    }

    QString sql = "SELECT ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, DATE_AJOUT, DATE_MODIF "
                  "FROM SALLE WHERE 1=1";

    if (c.capaciteMin > 0) {
        sql += " AND CAPACITE >= :capMin";
    }
    if (c.capaciteMax > 0) {
        sql += " AND CAPACITE <= :capMax";
    }
    if (!c.nomContient.trimmed().isEmpty()) {
        sql += " AND (TO_CHAR(ID_SALLE) LIKE :filtreNom "
               "      OR UPPER(NOM_SALLE) LIKE UPPER(:filtreNom) "
               "      OR UPPER(TYPE_SALLE) LIKE UPPER(:filtreNom))";
    }

    sql += " " + clauseOrderBySecurisee(c);

    QSqlQuery q(db);
    q.prepare(sql);
    if (c.capaciteMin > 0) {
        q.bindValue(":capMin", c.capaciteMin, QSql::In);
    }
    if (c.capaciteMax > 0) {
        q.bindValue(":capMax", c.capaciteMax, QSql::In);
    }
    if (!c.nomContient.trimmed().isEmpty()) {
        q.bindValue(":filtreNom", "%" + c.nomContient.trimmed() + "%", QSql::In);
    }

    if (!q.exec()) {
        signalerErreurSQL("Execution requete filtree SALLE", q.lastError());
        return resultat;
    }

    while (q.next()) {
        Salle s;
        s.id            = q.value(0).toLongLong();
        s.nom           = sqlStr(q.value(1));
        s.capacite      = q.value(2).toInt();
        s.type          = sqlStr(q.value(3));
        s.disponibilite = sqlStr(q.value(4));
        if (!q.value(5).isNull()) s.dateAjout = q.value(5).toDateTime();
        if (!q.value(6).isNull()) s.dateModif = q.value(6).toDateTime();
        parserNomSalle(s.nom, s.bloc, s.etage, s.numeroSalle);
        calculerDisponibiliteAutomatique(s);
        resultat.append(s);
    }

    return resultat;
}

// ==============================================================================
// SECTION 7 : AFFICHAGE, TABLEAU, STATISTIQUES & CONSULTATION
// ==============================================================================

void salle::remplirTableSalles()
{
    auto *t = ui->tableSalles;
    if (!t) return;
    viderTableSalles();

    const QVector<Salle> liste = chargerSallesFiltrees(m_triCourant);

    int row = 0;
    for (const Salle &s : liste) {
        insererLigneSalle(row++, s);
    }

    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setAlternatingRowColors(true);

    const int lastCol = t->columnCount() - 1;
    for (int c = 0; c < lastCol; ++c) {
        t->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Stretch);
    }
    if (lastCol >= 0) {
        t->horizontalHeader()->setSectionResizeMode(lastCol, QHeaderView::Fixed);
        t->setColumnWidth(lastCol, 220);
    }
    t->verticalHeader()->setDefaultSectionSize(44);
    t->setSortingEnabled(true);
}

void salle::insererLigneSalle(int row, const Salle &s)
{
    auto *t = ui->tableSalles;
    t->insertRow(row);

    t->setItem(row, 0, new QTableWidgetItem(QString::number(s.id)));
    t->setItem(row, 1, new QTableWidgetItem(s.nom));

    auto *capItem = new QTableWidgetItem;
    capItem->setData(Qt::DisplayRole, s.capacite);
    capItem->setTextAlignment(Qt::AlignCenter);
    t->setItem(row, 2, capItem);

    t->setItem(row, 3, new QTableWidgetItem(s.type));
    t->setCellWidget(row, 4, creerWidgetDisponibilite(s.estDisponible()));
    t->setCellWidget(row, 5, creerWidgetActions(s.id, s.nom));
}

QWidget *salle::creerWidgetDisponibilite(bool disponible)
{
    auto *container = new QWidget;
    auto *lay = new QHBoxLayout(container);
    lay->setContentsMargins(8, 4, 8, 4);
    lay->setSpacing(6);
    lay->setAlignment(Qt::AlignCenter);

    auto *dot = new QLabel(container);
    dot->setFixedSize(8, 8);
    dot->setStyleSheet(QString("background-color:%1; border-radius:4px;")
                           .arg(disponible ? Palette::succes : Palette::danger));
    lay->addWidget(dot);

    auto *lbl = new QLabel(disponible ? "Disponible" : "Indisponible", container);
    const QString couleurTexte = disponible ? "#34D399" : "#F87171";
    const QString fondBadge    = disponible ? "rgba(16, 185, 129, 0.12)" : "rgba(239, 68, 68, 0.12)";
    const QString bordBadge    = disponible ? "#059669" : "#DC2626";
    lbl->setStyleSheet(QString(
                           "QLabel { background-color:%1; color:%2; font-weight:800; font-size:11px;"
                           "border:1px solid %3; border-radius:6px; padding:3px 10px; }")
                           .arg(fondBadge, couleurTexte, bordBadge));
    lay->addWidget(lbl);

    return container;
}

QWidget *salle::creerWidgetActions(qint64 idSalle, const QString &nomSalle)
{
    auto *container = new QWidget;
    auto *lay = new QHBoxLayout(container);
    lay->setContentsMargins(4, 2, 4, 2);
    lay->setSpacing(4);

    auto makeBtn = [&](const QString &txt, const QString &bg, const QString &hover) {
        auto *b = new QPushButton(txt, container);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet(QString(
                             "QPushButton { background-color:%1; color:#FFF; border:none;"
                             "border-radius:4px; padding:4px 8px; font-size:10px; font-weight:800;}"
                             "QPushButton:hover { background-color:%2; }").arg(bg, hover));
        return b;
    };

    auto *btnVoir  = makeBtn("VOIR",     "#334155", "#475569");
    auto *btnModif = makeBtn("MODIFIER", Palette::accent, Palette::accentDark);
    auto *btnSuppr = makeBtn("SUPPR",    Palette::dangerDark, Palette::danger);

    lay->addWidget(btnVoir);
    lay->addWidget(btnModif);
    lay->addWidget(btnSuppr);

    QObject::connect(btnVoir,  &QPushButton::clicked, this,
                     [this, idSalle]() { ouvrirConsultationSalle(idSalle); });
    QObject::connect(btnModif, &QPushButton::clicked, this,
                     [this, idSalle]() { ouvrirModificationSalle(idSalle); });
    QObject::connect(btnSuppr, &QPushButton::clicked, this,
                     [this, idSalle, nomSalle]() { ouvrirSuppressionSalle(idSalle, nomSalle); });

    return container;
}

QPixmap salle::dessinerGraphiqueCirculaire(int dispo, int occupe, int total) const
{
    QPixmap pix(380, 270);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    p.setPen(QColor(Palette::accentGlow));
    p.setFont(QFont("Segoe UI", 9, QFont::Bold));
    p.drawText(6, 16, "A. Statistique dynamique — Disponibilite");

    const QRectF pieRect(24, 42, 168, 168);

    if (total <= 0) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Palette::carteAlt));
        p.drawEllipse(pieRect);

        p.setPen(QColor(Palette::texteMuted));
        p.setFont(QFont("Segoe UI", 9, QFont::Bold));
        p.drawText(pieRect, Qt::AlignCenter, "Aucune salle");
    } else {
        const int spanDispo  = (occupe == 0) ? 5760 : int(std::round(5760.0 * double(dispo) / total));
        const int spanOccupe = 5760 - spanDispo;

        p.setPen(QPen(QColor(Palette::carte), 2));

        if (spanDispo > 0) {
            p.setBrush(QColor(Palette::succes));
            p.drawPie(pieRect, 90 * 16, -spanDispo);
        }
        if (spanOccupe > 0) {
            p.setBrush(QColor(Palette::danger));
            p.drawPie(pieRect, (90 * 16) - spanDispo, -spanOccupe);
        }

        const double pctDispo  = 100.0 * double(dispo) / total;
        const double pctOccupe = 100.0 * double(occupe) / total;

        p.setFont(QFont("Segoe UI", 9, QFont::Bold));

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Palette::succes));
        p.drawRoundedRect(212, 76, 14, 14, 3, 3);
        p.setPen(QColor(Palette::texte));
        p.drawText(234, 88, QString("Disponible : %1").arg(dispo));
        p.setPen(QColor("#34D399"));
        p.drawText(234, 105, QString("(%1%)").arg(pctDispo, 0, 'f', 1));

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Palette::danger));
        p.drawRoundedRect(212, 134, 14, 14, 3, 3);
        p.setPen(QColor(Palette::texte));
        p.drawText(234, 146, QString("Indisponible : %1").arg(occupe));
        p.setPen(QColor("#F87171"));
        p.drawText(234, 163, QString("(%1%)").arg(pctOccupe, 0, 'f', 1));
    }

    p.end();
    return pix;
}

QPixmap salle::dessinerGraphiqueCapacites(const QMap<QString, int> &parCapacite) const
{
    QPixmap pix(380, 280);
    pix.fill(Qt::transparent);

    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    p.setPen(QColor(Palette::accentGlow));
    p.setFont(QFont("Segoe UI", 9, QFont::Bold));
    p.drawText(6, 16, "B. Barres verticales — Capacites");

    const QStringList tranches = {"< 10", "10-29", "30-59", "60+"};
    int maxVal = 1;
    for (const QString &tr : tranches) {
        if (parCapacite.value(tr, 0) > maxVal) maxVal = parCapacite.value(tr, 0);
    }

    const int baseY = 238;
    const int maxH  = 160;
    const int barW  = 52;
    const int gap   = 32;
    int x = 26;

    p.setFont(QFont("Segoe UI", 8, QFont::Bold));

    for (const QString &tr : tranches) {
        const int val = parCapacite.value(tr, 0);
        const int h   = int(maxH * (double(val) / maxVal));

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Palette::carteAlt));
        p.drawRoundedRect(x, baseY - maxH, barW, maxH, 5, 5);

        p.setBrush(QColor(Palette::accentGlow));
        p.drawRoundedRect(x, baseY - h, barW, qMax(2, h), 5, 5);

        p.setPen(QColor(Palette::texte));
        p.drawText(x, baseY - h - 6, barW, 14, Qt::AlignCenter, QString::number(val));
        p.drawText(x, baseY + 6, barW, 18, Qt::AlignCenter, tr);

        x += barW + gap;
    }

    p.end();
    return pix;
}

void salle::dessinerStatistiquesSalles()
{
    if (!m_lblStatsResume || !m_lblCamembertStats || !m_lblBarVerticale) return;

    const QVector<Salle> salles = chargerSallesFiltrees(CriteresTri{});
    const int total = salles.size();
    int dispo = 0, occupe = 0, capTotale = 0;
    QMap<QString, int> parCapacite;

    for (const Salle &s : salles) {
        if (s.estDisponible()) ++dispo;
        else ++occupe;
        capTotale += s.capacite;

        QString trancheCap;
        if (s.capacite < 10)      trancheCap = "< 10";
        else if (s.capacite < 30) trancheCap = "10-29";
        else if (s.capacite < 60) trancheCap = "30-59";
        else                      trancheCap = "60+";
        parCapacite[trancheCap]++;
    }

    m_statsTotal     = total;
    m_statsDispo     = dispo;
    m_statsOccupe    = occupe;
    m_statsCapTotale = capTotale;

    const double pctDispo  = (total > 0) ? (100.0 * dispo  / total) : 0.0;
    const double pctOccupe = (total > 0) ? (100.0 * occupe / total) : 0.0;

    m_lblStatsResume->setText(QString(
                                  "<div style='background:#1E293B;border:1px solid #334155;border-radius:8px;padding:8px 10px;font-size:11px;color:#F1F5F9;'>"
                                  "<b>Total :</b> %1 &nbsp;|&nbsp; "
                                  "<span style='color:#34D399;'><b>Dispo :</b> %2 (%3%)</span> &nbsp;|&nbsp; "
                                  "<span style='color:#F87171;'><b>Indispo :</b> %4 (%5%)</span><br>"
                                  "<b>Capacite cumulee :</b> %6 places"
                                  "</div>")
                                  .arg(total)
                                  .arg(dispo).arg(pctDispo, 0, 'f', 1)
                                  .arg(occupe).arg(pctOccupe, 0, 'f', 1)
                                  .arg(capTotale));

    m_lblCamembertStats->setPixmap(dessinerGraphiqueCirculaire(dispo, occupe, total));
    m_lblBarVerticale->setPixmap(dessinerGraphiqueCapacites(parCapacite));
}

void salle::mettreAJourTableauDeBordBas()
{
    if (!m_lblDashTotal || !m_lblDashDispo || !m_lblDashOccupe || !m_lblDashTaux || !m_lblDashMaj)
        return;

    const QVector<Salle> salles = chargerSallesFiltrees(CriteresTri{});
    const int total = salles.size();
    int dispo = 0, occupe = 0;
    for (const Salle &s : salles) {
        if (s.estDisponible()) ++dispo;
        else ++occupe;
    }
    const double taux = (total > 0) ? (100.0 * dispo / total) : 0.0;

    m_lblDashTotal->setText(QString("<b>Total salles :</b> %1").arg(total));
    m_lblDashDispo->setText(QString("<b>Disponibles :</b> %1").arg(dispo));
    m_lblDashOccupe->setText(QString("<b>Indisponibles :</b> %1").arg(occupe));
    m_lblDashTaux->setText(QString("<b>Taux dispo :</b> %1%").arg(taux, 0, 'f', 1));
    m_lblDashMaj->setText(QString("<b>Derniere MAJ :</b> %1")
                              .arg(QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm:ss")));
}

void salle::ouvrirConsultationSalle(qint64 idSalle)
{
    const auto opt = chargerSalle(idSalle);
    if (!opt.has_value()) {
        QMessageBox::warning(this, "Consultation salle",
                             QString("Aucune salle trouvee pour l'ID %1.").arg(idSalle));
        return;
    }
    const Salle &s = *opt;
    const QString msgOfficielVoir = genererMessageAutoConsultation(s);
    const QString remarqueAuto    = genererRemarqueAuto(s);
    const QString engagementAdmin = genererEngagementAdmin(s);

    // Enregistre la consultation en SQL dans HISTORIQUE_SALLE
    enregistrerHistoriqueSQL(idSalle, "CONSULTATION",
                             QString("Consultation officielle de la fiche salle <b>%1</b> (etat : <b>%2</b>).")
                                 .arg(s.nom.toHtmlEscaped(), s.disponibilite.toHtmlEscaped()),
                             engagementAdmin);

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Fiche Officielle — %1").arg(s.nom));
    dlg.setMinimumSize(720, 720);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(12);

    auto *header = new QHBoxLayout;
    auto *titre = new QLabel(QString(
                                 "<div style='font-size:22px;font-weight:900;color:%1;'>%2</div>"
                                 "<div style='font-size:11px;color:%3;margin-top:2px;'>Identifiant #%4 · %5 places · %6</div>")
                                 .arg(Palette::accentGlow, s.nom.toHtmlEscaped(), Palette::texteMuted)
                                 .arg(s.id).arg(s.capacite).arg(s.type.toHtmlEscaped()));
    titre->setTextFormat(Qt::RichText);
    header->addWidget(titre, 1);

    const QString dispoColor = s.estDisponible() ? Palette::succesDark : Palette::dangerDark;
    const QString dispoTexte = s.estDisponible() ? "DISPONIBLE" : "INDISPONIBLE";
    auto *badge = new QLabel(dispoTexte);
    badge->setStyleSheet(QString(
                             "background:%1; color:#FFFFFF; font-weight:900; font-size:10px;"
                             "padding:6px 14px; border-radius:12px;").arg(dispoColor));
    header->addWidget(badge, 0, Qt::AlignTop);
    lay->addLayout(header);

    auto *infos = new QFrame;
    infos->setStyleSheet(styleCarte());
    auto *infosLay = new QVBoxLayout(infos);
    infosLay->setContentsMargins(18, 12, 18, 12);

    auto row = [&](const QString &k, const QString &v) {
        auto *h = new QHBoxLayout;
        auto *lk = new QLabel(k);
        lk->setStyleSheet(QString("color:%1;font-weight:700;font-size:11px;")
                              .arg(Palette::accentGlow));
        auto *lv = new QLabel(v);
        lv->setStyleSheet(QString("color:%1;font-size:12px;").arg(Palette::texte));
        lv->setWordWrap(true);
        h->addWidget(lk, 0, Qt::AlignTop);
        h->addSpacing(16);
        h->addWidget(lv, 1);
        infosLay->addLayout(h);
    };
    row("Bloc / Etage / N°",   QString("%1 · etage %2/%3 · n° %4/%5")
                                 .arg(s.bloc).arg(s.etage).arg(LimitesSalle::ETAGES_MAX)
                                 .arg(s.numeroSalle, 2, 10, QChar('0')).arg(LimitesSalle::SALLES_PAR_ETAGE));
    row("Capacite",            QString("%1 places").arg(s.capacite));
    row("Type",                s.type);
    row("Disponibilite",       s.disponibilite);
    row("Date / Heure ajout",  s.dateAjout.isValid() ? s.dateAjout.toString("dd/MM/yyyy a HH:mm:ss") : "--");
    row("Derniere modif",      s.dateModif.isValid() ? s.dateModif.toString("dd/MM/yyyy a HH:mm:ss") : "--");
    row("Projets realises",    s.projetsRealises.isEmpty() ? "Aucun projet enregistre"
                                                        : s.projetsRealises.join(" · "));
    row("Employes associes",   s.employesAssocies.isEmpty() ? "Administration HACKNOVA"
                                                          : s.employesAssocies.join(", "));
    if (s.dateDebut.isValid() && s.dureeJours > 0) {
        row("Projet / Periode", QString("%1 — Du %2 au %3 (%4 j)")
                                    .arg(s.projetAssocie.isEmpty() ? "Reservation active" : s.projetAssocie,
                                         s.dateDebut.toString("dd/MM/yyyy"),
                                         s.dateFin.toString("dd/MM/yyyy"))
                                    .arg(s.dureeJours));
    } else {
        row("Projet / Reservation", "Aucune periode active enregistree");
    }
    lay->addWidget(infos);

    auto *embedEtat = creerCarteEmbed(
        &dlg,
        s.estDisponible() ? Palette::succes : Palette::warning,
        "MESSAGE OFFICIEL · ETAT D'EXPLOITATION",
        QString("Rapport d'etat — Salle %1").arg(s.nom),
        QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm:ss"),
        msgOfficielVoir + "<br>" + remarqueAuto.toHtmlEscaped());
    lay->addWidget(embedEtat);

    auto *embedAdmin = creerCarteEmbed(
        &dlg,
        Palette::accentGlow,
        "AVIS ADMINISTRATIF & ENGAGEMENT",
        "Certification & responsabilite de gestion",
        QString("Ref. SALLE-%1").arg(s.id),
        genererMessageAdministratif(s, "consultation"),
        QString("<b>Engagement officiel :</b> %1").arg(engagementAdmin.toHtmlEscaped()),
        "HACKNOVA · Direction de la logistique et des espaces");
    lay->addWidget(embedAdmin);

    lay->addStretch();

    auto *btns = new QHBoxLayout;
    btns->setSpacing(10);

    auto *btnHistorique = new QPushButton("HISTORIQUE OFFICIEL", &dlg);
    btnHistorique->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    QObject::connect(btnHistorique, &QPushButton::clicked, &dlg,
                     [this, idSalle]() { this->ouvrirHistoriqueSalle(idSalle); });

    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);

    btns->addWidget(btnHistorique);
    btns->addStretch();
    btns->addWidget(btnFermer);
    lay->addLayout(btns);

    dlg.exec();
}

// ==============================================================================
// SECTION 8 : ACTUALISATION, VALIDATION & LECTURE BASE SQL
// ==============================================================================

void salle::rafraichirSallesEtStats()
{
    remplirTableSalles();
    dessinerStatistiquesSalles();
    mettreAJourTableauDeBordBas();
}

void salle::viderFormulaireSalle()
{
    if (ui->lineEditSalleID)        ui->lineEditSalleID->clear();
    if (ui->comboBoxSalleBloc)      ui->comboBoxSalleBloc->setCurrentIndex(0);
    if (m_comboEtageForm)           m_comboEtageForm->setCurrentIndex(0);
    if (m_comboNumeroForm)          m_comboNumeroForm->setCurrentIndex(0);
    if (ui->spinBoxSalleCapacite)   ui->spinBoxSalleCapacite->setValue(0);
    if (ui->comboBoxSalleType)      ui->comboBoxSalleType->setCurrentIndex(0);
    if (ui->lineEditSalleTypeAutre) {
        ui->lineEditSalleTypeAutre->clear();
        ui->lineEditSalleTypeAutre->setVisible(false);
    }
    if (ui->comboBoxSalleDispo) {
        QSignalBlocker blocker(ui->comboBoxSalleDispo);
        ui->comboBoxSalleDispo->setCurrentIndex(0);
        m_dernierIndexDispoForm = 0;
    }
    if (ui->comboBoxSalleBloc) ui->comboBoxSalleBloc->setFocus();
}

void salle::viderTableSalles()
{
    auto *t = ui->tableSalles;
    if (!t) return;
    t->setSortingEnabled(false);

    for (int i = t->rowCount() - 1; i >= 0; --i) {
        for (int col : {4, 5}) {
            QWidget *w = t->cellWidget(i, col);
            if (w) {
                t->removeCellWidget(i, col);
                w->deleteLater();
            }
        }
    }
    t->clearContents();
    t->setRowCount(0);
}

int salle::compterSallesSurEtage(const QString &bloc, int etage, qint64 idExclu) const
{
    const QVector<Salle> toutes = chargerSallesFiltrees(CriteresTri{});
    int count = 0;
    for (const Salle &autre : toutes) {
        if (idExclu > 0 && autre.id == idExclu) continue;
        if (autre.bloc.compare(bloc.trimmed(), Qt::CaseInsensitive) == 0 && autre.etage == etage) {
            ++count;
        }
    }
    return count;
}

ResultatValidation salle::validerSaisieSalle(const Salle &s, const QString &typeAutre) const
{
    if (s.etage < 1 || s.etage > LimitesSalle::ETAGES_MAX) {
        return ResultatValidation::erreur(
            QString("L'etage doit etre compris entre 1 et %1.").arg(LimitesSalle::ETAGES_MAX), 3);
    }
    if (s.numeroSalle < 1 || s.numeroSalle > LimitesSalle::SALLES_PAR_ETAGE) {
        return ResultatValidation::erreur(
            QString("Le numero de salle doit etre compris entre 1 et %1 par etage.")
                .arg(LimitesSalle::SALLES_PAR_ETAGE), 2);
    }
    if (compterSallesSurEtage(s.bloc, s.etage, s.id) >= LimitesSalle::SALLES_PAR_ETAGE) {
        return ResultatValidation::erreur(
            QString("Limite atteinte : le bloc %1 / etage %2 contient deja %3 salles.")
                .arg(s.bloc, QString::number(s.etage), QString::number(LimitesSalle::SALLES_PAR_ETAGE)), 2);
    }
    if (s.capacite <= 0) {
        return ResultatValidation::erreur("La capacite doit etre strictement positive.", 0);
    }
    if (s.type.compare("Autre", Qt::CaseInsensitive) == 0 && typeAutre.trimmed().isEmpty()) {
        return ResultatValidation::erreur("Veuillez preciser le type de salle (champ Autre).", 1);
    }
    return ResultatValidation::ok();
}

void salle::focusChampFautif(int champFautif)
{
    switch (champFautif) {
    case 0: if (ui->spinBoxSalleCapacite)   ui->spinBoxSalleCapacite->setFocus();   break;
    case 1: if (ui->lineEditSalleTypeAutre) ui->lineEditSalleTypeAutre->setFocus(); break;
    case 2: if (m_comboNumeroForm)          m_comboNumeroForm->setFocus();          break;
    case 3: if (m_comboEtageForm)           m_comboEtageForm->setFocus();           break;
    default: break;
    }
}

void salle::calculerDisponibiliteAutomatique(Salle &s) const
{
    enrichirMetadonneesSQL(s);

    const QDate aujourdHui = QDate::currentDate();
    s.disponibilite = normaliserDisponibilite(s.disponibilite);
    const bool dispoBase = (s.disponibilite.compare("Disponible", Qt::CaseInsensitive) == 0);

    if (s.dateDebut.isValid() && s.dureeJours > 0) {
        s.dateFin = s.dateDebut.addDays(s.dureeJours - 1);
        if (s.dureeJours > 0 || (aujourdHui >= s.dateDebut && aujourdHui <= s.dateFin)) {
            s.disponibleAuto = false;
            s.disponibilite  = "Indisponible";
            return;
        }
    }

    s.disponibleAuto = dispoBase;
    s.disponibilite  = dispoBase ? "Disponible" : "Indisponible";
}

void salle::enrichirMetadonneesSQL(Salle &s) const
{
    if (s.id <= 0) return;

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return;

    // 1. Charge les affectations depuis AFFECTATION_SALLE
    QSqlQuery qAff(db);
    qAff.prepare("SELECT DATE_DEBUT, DUREE_JOURS, DATE_FIN, PROJET, EMPLOYES, STATUT "
                 "FROM AFFECTATION_SALLE "
                 "WHERE ID_SALLE = :id "
                 "ORDER BY DATE_DEBUT DESC, ID_AFFECTATION DESC");
    qAff.bindValue(":id", QString::number(s.id), QSql::In);

    bool premiereActive = false;
    QSet<QString> projetsSet;
    QSet<QString> employesSet;

    if (qAff.exec()) {
        while (qAff.next()) {
            const QDate dDeb   = qAff.value(0).toDate();
            const int dur      = qAff.value(1).toInt();
            const QDate dFin   = qAff.value(2).toDate();
            const QString proj = sqlStr(qAff.value(3));
            const QString emps = sqlStr(qAff.value(4));
            const QString st   = sqlStr(qAff.value(5)).toUpper();

            if (!proj.isEmpty() && !projetsSet.contains(proj.toUpper())) {
                projetsSet.insert(proj.toUpper());
                s.projetsRealises.append(proj);
            }
            for (const QString &emp : parserListeVirgule(emps)) {
                if (!employesSet.contains(emp.toUpper())) {
                    employesSet.insert(emp.toUpper());
                    s.employesAssocies.append(emp);
                }
            }

            if (!premiereActive && dDeb.isValid() && dur > 0 && st != "ANNULE" && st != "TERMINE") {
                premiereActive = true;
                s.dateDebut     = dDeb;
                s.dureeJours    = dur;
                s.dateFin       = dFin.isValid() ? dFin : dDeb.addDays(dur - 1);
                s.projetAssocie = proj;
            }
        }
    }

    if (!s.projetAssocie.trimmed().isEmpty() &&
        !s.projetsRealises.contains(s.projetAssocie.trimmed(), Qt::CaseInsensitive)) {
        s.projetsRealises.prepend(s.projetAssocie.trimmed());
    }
}

std::optional<Salle> salle::chargerSalle(qint64 idSalle) const
{
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return std::nullopt;

    QSqlQuery q(db);
    q.prepare("SELECT ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE, DATE_AJOUT, DATE_MODIF "
              "FROM SALLE WHERE ID_SALLE = :id");
    q.bindValue(":id", QString::number(idSalle), QSql::In);

    if (!q.exec() || !q.next()) return std::nullopt;

    Salle s;
    s.id            = q.value(0).toLongLong();
    s.nom           = sqlStr(q.value(1));
    s.capacite      = q.value(2).toInt();
    s.type          = sqlStr(q.value(3));
    s.disponibilite = sqlStr(q.value(4));
    if (!q.value(5).isNull()) s.dateAjout = q.value(5).toDateTime();
    if (!q.value(6).isNull()) s.dateModif = q.value(6).toDateTime();
    parserNomSalle(s.nom, s.bloc, s.etage, s.numeroSalle);
    calculerDisponibiliteAutomatique(s);
    return s;
}

bool salle::nomSalleExiste(const QString &nom, qint64 idExclu) const
{
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return false;

    QSqlQuery q(db);
    if (idExclu > 0) {
        q.prepare("SELECT COUNT(*) FROM SALLE "
                  "WHERE UPPER(TRIM(NOM_SALLE)) = UPPER(TRIM(:nom)) "
                  "  AND ID_SALLE <> :idExclu");
        q.bindValue(":idExclu", QString::number(idExclu), QSql::In);
    } else {
        q.prepare("SELECT COUNT(*) FROM SALLE "
                  "WHERE UPPER(TRIM(NOM_SALLE)) = UPPER(TRIM(:nom))");
    }
    q.bindValue(":nom", nom, QSql::In);
    if (!q.exec() || !q.next()) return false;
    return q.value(0).toInt() > 0;
}

QStringList salle::typesSalleDisponibles() const
{
    QSet<QString> types;
    if (ui->comboBoxSalleType) {
        for (int i = 0; i < ui->comboBoxSalleType->count(); ++i) {
            const QString t = ui->comboBoxSalleType->itemText(i).trimmed();
            if (!t.isEmpty()) types.insert(t);
        }
    }
    QSqlDatabase db = dbHacknova();
    if (db.isValid() && db.isOpen()) {
        QSqlQuery q(db);
        if (q.exec("SELECT DISTINCT TYPE_SALLE FROM SALLE WHERE TYPE_SALLE IS NOT NULL")) {
            while (q.next()) types.insert(sqlStr(q.value(0)));
        }
    }
    types.insert("Autre");
    return types.values();
}

QVector<Salle> salle::chargerSallesSelectionnees(const QVector<qint64> &ids) const
{
    QVector<Salle> res;
    for (qint64 id : ids) {
        auto opt = chargerSalle(id);
        if (opt.has_value()) res.append(*opt);
    }
    return res;
}

QVector<qint64> salle::idsSallesAffichees() const
{
    QVector<qint64> ids;
    auto *t = ui->tableSalles;
    if (!t) return ids;
    for (int r = 0; r < t->rowCount(); ++r) {
        QTableWidgetItem *it = t->item(r, 0);
        if (it) ids.append(it->text().toLongLong());
    }
    return ids;
}

void salle::onAnnulerSalle()
{
    viderFormulaireSalle();
}

// ==============================================================================
// SECTION 9 : AJOUT / INSERTION SQL (SALLE + HISTORIQUE_SALLE)
// ==============================================================================

void salle::onAjouterSalle()
{
    if (!ui->comboBoxSalleBloc || !m_comboEtageForm ||
        !m_comboNumeroForm || !ui->spinBoxSalleCapacite) return;

    Salle s;
    s.bloc        = ui->comboBoxSalleBloc->currentText().trimmed();
    s.etage       = m_comboEtageForm->currentData().toInt();
    s.numeroSalle = m_comboNumeroForm->currentData().toInt();
    s.capacite    = ui->spinBoxSalleCapacite->value();

    const QString dispoChoisie = ui->comboBoxSalleDispo
                                     ? ui->comboBoxSalleDispo->currentData().toString()
                                     : QString("Disponible");
    s.disponibilite = normaliserDisponibilite(dispoChoisie);

    const QString typeBase  = ui->comboBoxSalleType ? ui->comboBoxSalleType->currentText() : QString();
    const QString typeAutre = ui->lineEditSalleTypeAutre ? ui->lineEditSalleTypeAutre->text().trimmed() : QString();
    s.type = (typeBase.compare("Autre", Qt::CaseInsensitive) == 0) ? typeAutre : typeBase;

    s.nom = QString("%1-%2-%3")
                .arg(s.bloc)
                .arg(s.etage)
                .arg(s.numeroSalle, 2, 10, QChar('0'));

    const ResultatValidation v = validerSaisieSalle(s, typeAutre);
    if (!v.valide) {
        QMessageBox::warning(this, "Ajouter une salle", v.message);
        focusChampFautif(v.champFautif);
        return;
    }

    if (nomSalleExiste(s.nom)) {
        QMessageBox::warning(this, "Ajouter une salle",
                             QString("La salle « %1 » existe deja.").arg(s.nom));
        return;
    }

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || !db.transaction()) {
        signalerErreurSQL("Debut transaction insertion SALLE", db.lastError(), this);
        return;
    }

    QSqlQuery q(db);
    q.prepare("INSERT INTO SALLE "
              "(ID_SALLE, NOM_SALLE, CAPACITE, TYPE_SALLE, DISPONIBILITE) "
              "VALUES (SEQ_SALLE.NEXTVAL, :nom, :cap, :type, :dispo)");
    q.bindValue(":nom",   s.nom,           QSql::In);
    q.bindValue(":cap",   s.capacite,      QSql::In);
    q.bindValue(":type",  s.type,          QSql::In);
    q.bindValue(":dispo", s.disponibilite, QSql::In);

    if (!q.exec()) {
        db.rollback();
        signalerErreurSQL("Insertion dans SALLE", q.lastError(), this);
        return;
    }
    if (!db.commit()) {
        db.rollback();
        signalerErreurSQL("Validation (commit) insertion SALLE", db.lastError(), this);
        return;
    }

    qint64 newId = 0;
    QSqlQuery qId(db);
    if (qId.exec("SELECT SEQ_SALLE.CURRVAL FROM DUAL") && qId.next()) {
        newId = qId.value(0).toLongLong();
    }

    const QDateTime maintenant = QDateTime::currentDateTime();
    if (newId > 0) {
        s.id = newId;
        enregistrerHistoriqueSQL(newId, "AJOUT",
                                 QString("Creation officielle de la salle <b>%1</b> (%2 · %3 places · Etat : <b>%4</b>) "
                                         "le <b>%5</b>.")
                                     .arg(s.nom.toHtmlEscaped(), s.type.toHtmlEscaped())
                                     .arg(s.capacite)
                                     .arg(s.disponibilite.toHtmlEscaped(),
                                          maintenant.toString("dd/MM/yyyy a HH:mm:ss")),
                                 genererEngagementAdmin(s));
    }

    QMessageBox::information(this, "Notification Officielle — Creation de salle",
                             QString("La salle <b>%1</b> a ete enregistree avec succes dans Oracle.<br>"
                                     "Disponibilite : <b>%2</b><br>"
                                     "Heure systeme : <b>%3</b>")
                                 .arg(s.nom.toHtmlEscaped(),
                                      s.disponibilite.toHtmlEscaped(),
                                      maintenant.toString("dd/MM/yyyy HH:mm:ss")));
    viderFormulaireSalle();
    rafraichirSallesEtStats();
}

// ==============================================================================
// SECTION 10 : MODIFICATION DE SALLE (SQL SALLE + AFFECTATION_SALLE + HISTORIQUE_SALLE)
// ==============================================================================

void salle::ouvrirModificationSalle(qint64 idSalle)
{
    const auto opt = chargerSalle(idSalle);
    if (!opt.has_value()) {
        QMessageBox::warning(this, "Modifier une salle", "Salle introuvable.");
        return;
    }
    const Salle s = *opt;

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Modifier la salle %1").arg(s.nom));
    dlg.setMinimumWidth(560);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(12);

    auto *titre = new QLabel(QString("<h2 style='color:%1;margin:0;'>Modifier — %2 (ID #%3)</h2>")
                                 .arg(Palette::accentGlow, s.nom.toHtmlEscaped()).arg(s.id));
    lay->addWidget(titre);

    auto *form = new QFormLayout;
    form->setSpacing(10);

    auto *cbBloc = new QComboBox(&dlg);
    cbBloc->addItems({"A", "B", "C", "D", "E", "F", "G", "H"});
    const int idxBloc = cbBloc->findText(s.bloc, Qt::MatchFixedString);
    if (idxBloc >= 0) cbBloc->setCurrentIndex(idxBloc);
    cbBloc->setStyleSheet(styleChamp());

    auto *cbEtage = new QComboBox(&dlg);
    for (int e = 1; e <= LimitesSalle::ETAGES_MAX; ++e) {
        cbEtage->addItem(QString("Étage %1").arg(e), e);
    }
    const int idxEtage = cbEtage->findData(s.etage);
    cbEtage->setCurrentIndex(idxEtage >= 0 ? idxEtage : 0);
    cbEtage->setStyleSheet(styleChamp());

    auto *cbNumero = new QComboBox(&dlg);
    for (int n = 1; n <= LimitesSalle::SALLES_PAR_ETAGE; ++n) {
        cbNumero->addItem(QString("N° %1").arg(n, 2, 10, QChar('0')), n);
    }
    const int idxNum = cbNumero->findData(s.numeroSalle);
    cbNumero->setCurrentIndex(idxNum >= 0 ? idxNum : 0);
    cbNumero->setStyleSheet(styleChamp());

    auto *lblApercuNom = new QLabel(&dlg);
    lblApercuNom->setStyleSheet(QString("color:%1;font-weight:800;").arg(Palette::accentGlow));
    auto majApercuNom = [&]() {
        lblApercuNom->setText(QString("%1-%2-%3")
                                  .arg(cbBloc->currentText(),
                                       QString::number(cbEtage->currentData().toInt()),
                                       QString("%1").arg(cbNumero->currentData().toInt(), 2, 10, QChar('0'))));
    };
    majApercuNom();
    QObject::connect(cbBloc, &QComboBox::currentTextChanged, &dlg, [&](const QString &){ majApercuNom(); });
    QObject::connect(cbEtage, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int){ majApercuNom(); });
    QObject::connect(cbNumero, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int){ majApercuNom(); });

    auto *spCap = new QSpinBox(&dlg);
    spCap->setRange(1, 9999);
    spCap->setValue(s.capacite);
    spCap->setStyleSheet(styleChamp());

    auto *cbType = new QComboBox(&dlg);
    cbType->addItems(typesSalleDisponibles());
    const int idxType = cbType->findText(s.type, Qt::MatchFixedString);
    if (idxType >= 0) {
        cbType->setCurrentIndex(idxType);
    } else {
        cbType->addItem(s.type);
        cbType->setCurrentIndex(cbType->count() - 1);
    }
    cbType->setStyleSheet(styleChamp());

    auto *edAutre = new QLineEdit(&dlg);
    edAutre->setPlaceholderText("Saisissez le nouveau type de salle...");
    edAutre->setText((cbType->currentText().compare("Autre", Qt::CaseInsensitive) == 0) ? QString() : s.type);
    edAutre->setStyleSheet(styleChamp());
    edAutre->setVisible(cbType->currentText().compare("Autre", Qt::CaseInsensitive) == 0);

    QObject::connect(cbType, &QComboBox::currentTextChanged, &dlg, [edAutre](const QString &txt) {
        const bool isAutre = (txt.compare("Autre", Qt::CaseInsensitive) == 0);
        edAutre->setVisible(isAutre);
        if (isAutre) {
            edAutre->setFocus();
        } else {
            edAutre->clear();
        }
    });

    auto *cbDispo = new QComboBox(&dlg);
    cbDispo->addItems({"Disponible", "Indisponible"});
    cbDispo->setCurrentIndex(s.estDisponible() ? 0 : 1);
    cbDispo->setStyleSheet(styleChamp());

    auto *edProjet = new QLineEdit(&dlg);
    edProjet->setPlaceholderText("Projet / evenement (optionnel)");
    edProjet->setText(s.projetAssocie);
    edProjet->setStyleSheet(styleChamp());

    auto *edEmployes = new QLineEdit(&dlg);
    edEmployes->setPlaceholderText("Employes / Responsables separes par virgule");
    edEmployes->setText(s.employesAssocies.join(", "));
    edEmployes->setStyleSheet(styleChamp());

    auto *dtDebut = new QDateEdit(&dlg);
    dtDebut->setCalendarPopup(true);
    dtDebut->setDisplayFormat("dd/MM/yyyy");
    dtDebut->setDate(s.dateDebut.isValid() ? s.dateDebut : QDate::currentDate());
    dtDebut->setStyleSheet(styleChamp());

    auto *spDuree = new QSpinBox(&dlg);
    spDuree->setRange(0, 365);
    spDuree->setSuffix(" jour(s)");
    spDuree->setValue(s.dureeJours);
    spDuree->setStyleSheet(styleChamp());

    auto *lblFinCalc = new QLabel(&dlg);
    lblFinCalc->setStyleSheet(QString("color:%1;font-weight:700;").arg(Palette::accentGlow));

    auto appliquerRegleDureeEtPeriode = [&]() {
        const int dur = spDuree->value();
        if (dur <= 0) {
            cbDispo->setEnabled(true);
            lblFinCalc->setStyleSheet(QString("color:%1;font-weight:700;").arg(Palette::accentGlow));
            lblFinCalc->setText("Aucune duree definie (disponibilite modifiable manuellement)");
        } else {
            const QDate fin = dtDebut->date().addDays(dur - 1);
            QSignalBlocker blkDispo(cbDispo);
            cbDispo->setCurrentIndex(1);
            cbDispo->setEnabled(false);
            lblFinCalc->setStyleSheet(QString("color:#F87171;font-weight:800;"));
            lblFinCalc->setText(QString("Durée %1 j (%2 -> %3) : Salle automatiquement INDISPONIBLE")
                                    .arg(dur)
                                    .arg(dtDebut->date().toString("dd/MM/yyyy"),
                                         fin.toString("dd/MM/yyyy")));
        }
    };
    appliquerRegleDureeEtPeriode();

    QObject::connect(dtDebut, &QDateEdit::dateChanged, &dlg, [&](const QDate &) { appliquerRegleDureeEtPeriode(); });
    QObject::connect(spDuree, &QSpinBox::valueChanged, &dlg, [&](int) { appliquerRegleDureeEtPeriode(); });

    form->addRow("Bloc :",               cbBloc);
    form->addRow("Étage :",              cbEtage);
    form->addRow("N° Salle :",           cbNumero);
    form->addRow("Nouveau nom :",        lblApercuNom);
    form->addRow("Capacite :",           spCap);
    form->addRow("Type :",               cbType);
    form->addRow("Type (Autre) :",       edAutre);
    form->addRow("Disponibilite :",      cbDispo);
    form->addRow("Projet associe :",     edProjet);
    form->addRow("Employes associes :",  edEmployes);
    form->addRow("Date debut :",         dtDebut);
    form->addRow("Duree :",              spDuree);
    form->addRow("Periode / Dispo :",    lblFinCalc);
    lay->addLayout(form);

    auto *btns = new QHBoxLayout;
    btns->addStretch();
    auto *btnAnnuler = new QPushButton("Annuler", &dlg);
    btnAnnuler->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    auto *btnValider = new QPushButton("Enregistrer", &dlg);
    btnValider->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    btns->addWidget(btnAnnuler);
    btns->addWidget(btnValider);
    lay->addLayout(btns);

    QObject::connect(btnAnnuler, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(btnValider, &QPushButton::clicked, [&]() {
        const QString blocChoisi   = cbBloc->currentText();
        const int     etageChoisi  = cbEtage->currentData().toInt();
        const int     numeroChoisi = cbNumero->currentData().toInt();
        const QString nouveauNom   = QString("%1-%2-%3")
                                       .arg(blocChoisi,
                                            QString::number(etageChoisi),
                                            QString("%1").arg(numeroChoisi, 2, 10, QChar('0')));

        if (etageChoisi < 1 || etageChoisi > LimitesSalle::ETAGES_MAX) {
            QMessageBox::warning(&dlg, "Limite etages",
                                 QString("L'etage doit etre entre 1 et %1.").arg(LimitesSalle::ETAGES_MAX));
            return;
        }
        if (numeroChoisi < 1 || numeroChoisi > LimitesSalle::SALLES_PAR_ETAGE) {
            QMessageBox::warning(&dlg, "Limite salles",
                                 QString("Le numero de salle doit etre entre 1 et %1.")
                                     .arg(LimitesSalle::SALLES_PAR_ETAGE));
            return;
        }

        const bool changeEtageOuBloc =
            (blocChoisi.compare(s.bloc, Qt::CaseInsensitive) != 0 || etageChoisi != s.etage);
        if (changeEtageOuBloc && compterSallesSurEtage(blocChoisi, etageChoisi, idSalle) >= LimitesSalle::SALLES_PAR_ETAGE) {
            QMessageBox::warning(&dlg, "Limite atteinte",
                                 QString("Le bloc %1 / etage %2 contient deja %3 salles.")
                                     .arg(blocChoisi, QString::number(etageChoisi),
                                          QString::number(LimitesSalle::SALLES_PAR_ETAGE)));
            return;
        }

        if (nomSalleExiste(nouveauNom, idSalle)) {
            QMessageBox::warning(&dlg, "Nom existant",
                                 QString("Une autre salle porte deja le nom « %1 ».").arg(nouveauNom));
            return;
        }

        QString finalType = cbType->currentText().trimmed();
        if (finalType.compare("Autre", Qt::CaseInsensitive) == 0) {
            const QString saisieAutre = edAutre->text().trimmed();
            if (saisieAutre.isEmpty()) {
                QMessageBox::warning(&dlg, "Type requis",
                                     "Veuillez saisir le libelle du type dans le champ « Autre ».");
                edAutre->setFocus();
                return;
            }
            finalType = saisieAutre;
        }

        const QDate dDeb = dtDebut->date();
        const int dur    = spDuree->value();

        QDate cDeb, cFin;
        if (dur > 0 && aChevauchementAffectationSQL(idSalle, dDeb, dur, &cDeb, &cFin)) {
            QMessageBox::warning(&dlg, "Chevauchement detecte",
                                 QString("Conflit de periode en base sur cette salle (%1 -> %2).")
                                     .arg(cDeb.toString("dd/MM/yyyy"), cFin.toString("dd/MM/yyyy")));
            return;
        }

        const QString dispoFinale = (dur > 0) ? QString("Indisponible") : cbDispo->currentText();

        QSqlDatabase db2 = dbHacknova();
        if (!db2.isValid() || !db2.isOpen() || !db2.transaction()) return;

        QSqlQuery u(db2);
        u.prepare("UPDATE SALLE SET NOM_SALLE = :nom, CAPACITE = :cap, TYPE_SALLE = :type, "
                  "DISPONIBILITE = :dispo WHERE ID_SALLE = :id");
        u.bindValue(":nom",   nouveauNom,              QSql::In);
        u.bindValue(":cap",   spCap->value(),            QSql::In);
        u.bindValue(":type",  finalType,               QSql::In);
        u.bindValue(":dispo", dispoFinale,             QSql::In);
        u.bindValue(":id",    QString::number(idSalle), QSql::In);

        if (!u.exec()) {
            db2.rollback();
            signalerErreurSQL("Mise a jour SALLE", u.lastError(), &dlg);
            return;
        }
        if (!db2.commit()) {
            db2.rollback();
            signalerErreurSQL("Validation mise a jour SALLE", db2.lastError(), &dlg);
            return;
        }

        const QString projTrim     = edProjet->text().trimmed();
        const QStringList empListe = parserListeVirgule(edEmployes->text());
        const QString empCsv       = empListe.join(", ");

        if (dur > 0) {
            const QString nomProj = projTrim.isEmpty() ? QString("Projet") : projTrim;
            upsertAffectationActiveSQL(idSalle, dDeb, dur, qMax(1, s.capacite), nomProj, empCsv);
        } else {
            supprimerAffectationsSQL(idSalle);
        }

        Salle modSalle = s;
        modSalle.nom           = nouveauNom;
        modSalle.capacite      = spCap->value();
        modSalle.type          = finalType;
        modSalle.disponibilite = dispoFinale;

        enregistrerHistoriqueSQL(idSalle, "MODIFICATION",
                                 QString("Mise a jour complete : nom <b>%1</b>, capacite <b>%2 places</b>, categorie <b>%3</b>, "
                                         "etat <b>%4</b>%5%6.")
                                     .arg(nouveauNom.toHtmlEscaped())
                                     .arg(spCap->value()).arg(finalType.toHtmlEscaped(), dispoFinale.toHtmlEscaped())
                                     .arg(dur > 0 ? QString(", duree <b>%1 j</b> (%2 -> %3, projet : <b>%4</b>) -> Indisponible auto")
                                                        .arg(dur)
                                                        .arg(dDeb.toString("dd/MM/yyyy"),
                                                             dDeb.addDays(dur - 1).toString("dd/MM/yyyy"),
                                                             (projTrim.isEmpty() ? "Projet" : projTrim).toHtmlEscaped())
                                                  : QString(", sans duree"))
                                     .arg(empListe.isEmpty() ? QString()
                                                             : QString(", employes : <b>%1</b>").arg(empListe.join(", ").toHtmlEscaped())),
                                 genererEngagementAdmin(modSalle));

        dlg.accept();
        rafraichirSallesEtStats();
        QMessageBox::information(this, "Notification Officielle — Mise a jour",
                                 QString("La salle <b>%1</b> a ete mise a jour avec succes (État : <b>%2</b>).")
                                     .arg(nouveauNom.toHtmlEscaped(), dispoFinale.toHtmlEscaped()));
    });

    dlg.exec();
}

// ==============================================================================
// SECTION 11 : SUPPRESSION SQL
// ==============================================================================

void salle::ouvrirSuppressionSalle(qint64 idSalle, const QString &nomSalle)
{
    if (QMessageBox::question(this, "Supprimer une salle",
                              QString("Supprimer definitivement « %1 » ?").arg(nomSalle),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || !db.transaction()) {
        signalerErreurSQL("Debut suppression SALLE", db.lastError(), this);
        return;
    }

    QSqlQuery q(db);
    q.prepare("DELETE FROM SALLE WHERE ID_SALLE = :id");
    q.bindValue(":id", QString::number(idSalle), QSql::In);

    if (!q.exec() || !db.commit()) {
        db.rollback();
        signalerErreurSQL("Suppression SALLE", q.lastError(), this);
        return;
    }

    QMessageBox::information(this, "Notification Officielle — Suppression",
                             QString("La salle <b>%1</b> a ete retiree du referentiel.")
                                 .arg(nomSalle.toHtmlEscaped()));
    rafraichirSallesEtStats();
}

// ==============================================================================
// SECTION 12 : HISTORIQUE SQL, AFFECTATION SQL & EXPORT PDF
// ==============================================================================

bool salle::enregistrerHistoriqueSQL(qint64 idSalle, const QString &categorie,
                                     const QString &detail, const QString &engagement) const
{
    if (idSalle <= 0) return false;

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) {
        signalerErreurSQL("Insertion HISTORIQUE_SALLE (connexion)", db.lastError());
        return false;
    }

    QSqlQuery q(db);
    q.prepare("INSERT INTO HISTORIQUE_SALLE "
              "(ID_HISTORIQUE, ID_SALLE, DATE_HEURE, CATEGORIE, DETAIL, ENGAGEMENT) "
              "VALUES (SEQ_HISTORIQUE_SALLE.NEXTVAL, :id_salle, SYSTIMESTAMP, :cat, :detail, :eng)");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    q.bindValue(":cat",      categorie.trimmed().toUpper(), QSql::In);
    q.bindValue(":detail",   detail.trimmed(), QSql::In);
    q.bindValue(":eng",      engagement.trimmed(), QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Execution INSERT HISTORIQUE_SALLE", q.lastError());
        return false;
    }
    return true;
}

QVector<EntreeHistoriqueSalle> salle::chargerHistoriqueSQL(qint64 idSalle) const
{
    QVector<EntreeHistoriqueSalle> entries;
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || idSalle <= 0) return entries;

    QSqlQuery q(db);
    q.prepare("SELECT ID_HISTORIQUE, DATE_HEURE, CATEGORIE, DETAIL, ENGAGEMENT "
              "FROM HISTORIQUE_SALLE "
              "WHERE ID_SALLE = :id_salle "
              "ORDER BY DATE_HEURE DESC, ID_HISTORIQUE DESC");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Lecture HISTORIQUE_SALLE", q.lastError());
        return entries;
    }

    while (q.next()) {
        EntreeHistoriqueSalle e;
        e.idHistorique = q.value(0).toLongLong();
        e.dateHeure    = q.value(1).toDateTime();
        e.categorie    = sqlStr(q.value(2)).toUpper();
        e.detail       = sqlStr(q.value(3));
        e.engagement   = sqlStr(q.value(4));
        entries.append(e);
    }
    return entries;
}

int salle::compterHistoriqueSQL(qint64 idSalle) const
{
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || idSalle <= 0) return 0;

    QSqlQuery q(db);
    q.prepare("SELECT COUNT(*) FROM HISTORIQUE_SALLE WHERE ID_SALLE = :id_salle");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    if (!q.exec() || !q.next()) return 0;
    return q.value(0).toInt();
}

bool salle::aChevauchementAffectationSQL(qint64 idSalle, const QDate &dDeb, int duree,
                                         QDate *conflitDebut, QDate *conflitFin) const
{
    if (!dDeb.isValid() || duree <= 0 || idSalle <= 0) return false;
    const QDate dFin = dDeb.addDays(duree - 1);

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return false;

    QSqlQuery q(db);
    q.prepare("SELECT DATE_DEBUT, DATE_FIN "
              "FROM AFFECTATION_SALLE "
              "WHERE ID_SALLE = :id_salle "
              "  AND STATUT IN ('ACTIF', 'EN_COURS', 'AFFECTEE') "
              "  AND NOT (:d_fin < DATE_DEBUT OR :d_deb > DATE_FIN)");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    q.bindValue(":d_fin",    dFin, QSql::In);
    q.bindValue(":d_deb",    dDeb, QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Verification chevauchement AFFECTATION_SALLE", q.lastError());
        return false;
    }

    if (q.next()) {
        if (conflitDebut) *conflitDebut = q.value(0).toDate();
        if (conflitFin)   *conflitFin   = q.value(1).toDate();
        return true;
    }
    return false;
}

bool salle::upsertAffectationActiveSQL(qint64 idSalle, const QDate &dDeb, int duree,
                                       int effectif, const QString &projet,
                                       const QString &employesCsv) const
{
    if (idSalle <= 0 || !dDeb.isValid() || duree <= 0) return false;
    const QDate dFin = dDeb.addDays(duree - 1);

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return false;

    QSqlQuery qCheck(db);
    qCheck.prepare("SELECT ID_AFFECTATION FROM AFFECTATION_SALLE "
                   "WHERE ID_SALLE = :id_salle AND STATUT IN ('ACTIF', 'EN_COURS', 'AFFECTEE') "
                   "ORDER BY ID_AFFECTATION DESC");
    qCheck.bindValue(":id_salle", QString::number(idSalle), QSql::In);

    if (qCheck.exec() && qCheck.next()) {
        const qint64 idAff = qCheck.value(0).toLongLong();
        QSqlQuery qUpd(db);
        qUpd.prepare("UPDATE AFFECTATION_SALLE SET "
                     "DATE_DEBUT = :d_deb, DUREE_JOURS = :dur, DATE_FIN = :d_fin, "
                     "EFFECTIF = :eff, PROJET = :proj, EMPLOYES = :emps, STATUT = 'ACTIF' "
                     "WHERE ID_AFFECTATION = :id_aff");
        qUpd.bindValue(":d_deb",  dDeb, QSql::In);
        qUpd.bindValue(":dur",    duree, QSql::In);
        qUpd.bindValue(":d_fin",  dFin, QSql::In);
        qUpd.bindValue(":eff",    effectif, QSql::In);
        qUpd.bindValue(":proj",   projet, QSql::In);
        qUpd.bindValue(":emps",   employesCsv, QSql::In);
        qUpd.bindValue(":id_aff", QString::number(idAff), QSql::In);
        if (!qUpd.exec()) {
            signalerErreurSQL("Mise a jour AFFECTATION_SALLE", qUpd.lastError());
            return false;
        }
        return true;
    }

    QSqlQuery qIns(db);
    qIns.prepare("INSERT INTO AFFECTATION_SALLE "
                 "(ID_AFFECTATION, ID_SALLE, DATE_DEBUT, DUREE_JOURS, DATE_FIN, "
                 " EFFECTIF, PROJET, EMPLOYES, STATUT, DATE_CREATION) "
                 "VALUES (SEQ_AFFECTATION_SALLE.NEXTVAL, :id_salle, :d_deb, :dur, :d_fin, "
                 "        :eff, :proj, :emps, 'ACTIF', SYSTIMESTAMP)");
    qIns.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    qIns.bindValue(":d_deb",    dDeb, QSql::In);
    qIns.bindValue(":dur",      duree, QSql::In);
    qIns.bindValue(":d_fin",    dFin, QSql::In);
    qIns.bindValue(":eff",      effectif, QSql::In);
    qIns.bindValue(":proj",     projet, QSql::In);
    qIns.bindValue(":emps",     employesCsv, QSql::In);

    if (!qIns.exec()) {
        signalerErreurSQL("Insertion AFFECTATION_SALLE", qIns.lastError());
        return false;
    }
    return true;
}

bool salle::supprimerAffectationsSQL(qint64 idSalle) const
{
    if (idSalle <= 0) return false;
    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) return false;

    QSqlQuery q(db);
    q.prepare("DELETE FROM AFFECTATION_SALLE WHERE ID_SALLE = :id_salle");
    q.bindValue(":id_salle", QString::number(idSalle), QSql::In);
    if (!q.exec()) {
        signalerErreurSQL("Suppression AFFECTATION_SALLE", q.lastError());
        return false;
    }
    return true;
}

QString salle::genererRemarqueAuto(const Salle &s) const
{
    QStringList notes;
    if (s.estDisponible()) notes << "Salle prete a etre utilisee.";
    else notes << "Salle indisponible ou actuellement occupee.";

    if (s.capacite < 5)       notes << QString("Capacite tres reduite (%1 places).").arg(s.capacite);
    else if (s.capacite < 15) notes << QString("Capacite moyenne (%1 places).").arg(s.capacite);
    else                      notes << QString("Grande capacite (%1 places).").arg(s.capacite);

    return notes.join(" ");
}

QString salle::genererEngagementAdmin(const Salle &s) const
{
    return QString("Je, administrateur HACKNOVA, engage ma responsabilite sur l'utilisation "
                   "conforme de la salle « %1 » (ID %2, type %3, capacite %4).")
        .arg(s.nom, QString::number(s.id), s.type, QString::number(s.capacite));
}

QString salle::genererMessageAdministratif(const Salle &s, const QString &contexte) const
{
    const QString nom  = s.nom.toHtmlEscaped();
    const QString type = s.type.toHtmlEscaped();
    const QString cap  = QString::number(s.capacite);

    if (contexte == "consultation") {
        if (s.estDisponible()) {
            return QString("La salle <b>%1</b> (%2, %3 places) est <b>disponible</b> a la date du %4.")
            .arg(nom, type, cap, QDate::currentDate().toString("dd/MM/yyyy"));
        }
        return QString("La salle <b>%1</b> est actuellement <b>indisponible</b> a la date du %2.")
            .arg(nom, QDate::currentDate().toString("dd/MM/yyyy"));
    }
    return QString("Salle <b>%1</b> — type %2 — capacite %3 personnes.").arg(nom, type, cap);
}

QString salle::genererMessageAutoConsultation(const Salle &s) const
{
    const QString etatOfficiel = s.estDisponible()
    ? QString("La direction operationnelle HACKNOVA certifie que la salle <b>%1</b> est declaree "
              "<span style='color:#34D399;font-weight:700;'>DISPONIBLE</span> et prete pour l'accueil d'une equipe ou d'un atelier.")
            .arg(s.nom.toHtmlEscaped())
    : QString("La direction operationnelle HACKNOVA signale que la salle <b>%1</b> est actuellement "
              "<span style='color:#F87171;font-weight:700;'>INDISPONIBLE</span> ; toute affectation doit verifier le planning actif.")
            .arg(s.nom.toHtmlEscaped());

    const QString recommandation = (s.capacite >= 25)
                                       ? QString("Dimensionnement valide pour sessions plenieres, ateliers collaboratifs ou presentations (%1 places).")
                                             .arg(s.capacite)
                                       : QString("Dimensionnement adapte pour cellule projet, sprint technique ou session dediee (%1 places).")
                                             .arg(s.capacite);

    return QString("%1<br><span style='color:#94A3B8;'>%2</span>").arg(etatOfficiel, recommandation);
}

void salle::exporterHistoriqueSallePDF(qint64 idSalle, const QString &nomSalle,
                                       const QString &syntheseCorps,
                                       const QVector<EntreeHistoriqueSalle> &entries,
                                       QWidget *parentDlg)
{
    const QString chemin = QFileDialog::getSaveFileName(
        parentDlg, "Exporter l'historique officiel en PDF",
        QString("historique_salle_%1_%2.pdf")
            .arg(nomSalle, QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss")),
        "Fichiers PDF (*.pdf)");
    if (chemin.isEmpty()) return;

    QPrinter printer(QPrinter::ScreenResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(chemin);
    printer.setPageOrientation(QPageLayout::Portrait);
    printer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);

    QString docHtml = QString(
                          "<html><head><meta charset='utf-8'/><style>"
                          "body { font-family:'Segoe UI',Arial,sans-serif; font-size:10pt; color:#1E293B; margin:0; }"
                          "h1 { color:#4338CA; font-size:18pt; margin:0 0 4px 0; }"
                          ".meta { color:#64748B; font-size:9pt; margin-bottom:14px; }"
                          ".card { border:1px solid #CBD5E1; border-left:4px solid #4338CA;"
                          "border-radius:6px; padding:10px 14px; margin-bottom:10px; background:#F8FAFC; }"
                          ".badge { font-size:8pt; font-weight:bold; color:#4338CA; text-transform:uppercase; }"
                          ".date { font-size:8pt; color:#64748B; }"
                          ".eng { margin-top:6px; padding-top:6px; border-top:1px solid #E2E8F0;"
                          "color:#3730A3; font-style:italic; font-size:9pt; }"
                          "</style></head><body>"
                          "<h1>Historique Officiel — Salle %1 (ID #%2)</h1>"
                          "<div class='meta'>Document officiel PDF genere le %3 · HACKNOVA</div>"
                          "<div class='card'>%4</div>")
                          .arg(nomSalle.toHtmlEscaped())
                          .arg(idSalle)
                          .arg(QDateTime::currentDateTime().toString("dd/MM/yyyy a HH:mm:ss"),
                               syntheseCorps);

    for (const auto &e : entries) {
        docHtml += QString(
                       "<div class='card'>"
                       "<div class='badge'>%1 · <span class='date'>%2</span></div>"
                       "<div style='margin-top:4px;'>%3</div>%4"
                       "</div>")
                       .arg(e.categorie.toHtmlEscaped(),
                            e.dateHeure.toString("dd/MM/yyyy HH:mm:ss").toHtmlEscaped(),
                            e.detail,
                            e.engagement.isEmpty()
                                ? QString()
                                : QString("<div class='eng'>%1</div>").arg(e.engagement.toHtmlEscaped()));
    }
    docHtml += "</body></html>";

    QTextDocument doc;
    doc.setHtml(docHtml);
    doc.setDocumentMargin(0);
    const QRectF pageRect = printer.pageLayout().paintRectPixels(printer.resolution());
    doc.setPageSize(QSizeF(pageRect.width(), pageRect.height()));
    doc.print(&printer);

    QMessageBox::information(parentDlg, "Export PDF reussi",
                             QString("L'historique officiel a ete exporte en PDF :\n%1").arg(chemin));
}

void salle::ouvrirHistoriqueSalle(qint64 idSalle)
{
    const auto opt = chargerSalle(idSalle);
    const QString nomSalle = opt.has_value() ? opt->nom : QString("Salle #%1").arg(idSalle);

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Historique Officiel & Fiche Complete — %1").arg(nomSalle));
    dlg.setMinimumSize(820, 680);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(12);

    const QString dateAjoutStr = opt.has_value() && opt->dateAjout.isValid()
                                     ? opt->dateAjout.toString("dd/MM/yyyy a HH:mm:ss")
                                     : QDateTime::currentDateTime().toString("dd/MM/yyyy a HH:mm:ss");

    const QString projetsHtml = (opt.has_value() && !opt->projetsRealises.isEmpty())
                                    ? opt->projetsRealises.join(" · ").toHtmlEscaped()
                                    : "<span style='color:#94A3B8;'>Aucun projet enregistre pour le moment</span>";

    const QString employesHtml = (opt.has_value() && !opt->employesAssocies.isEmpty())
                                     ? opt->employesAssocies.join(", ").toHtmlEscaped()
                                     : "<span style='color:#94A3B8;'>Administration HACKNOVA</span>";

    const QString periodeHtml = (opt.has_value() && opt->dateDebut.isValid() && opt->dureeJours > 0)
                                    ? QString("Du <b>%1</b> au <b>%2</b> (<b>%3 jour(s)</b>)")
                                          .arg(opt->dateDebut.toString("dd/MM/yyyy"),
                                               opt->dateFin.toString("dd/MM/yyyy"))
                                          .arg(opt->dureeJours)
                                    : "<span style='color:#94A3B8;'>Aucune reservation active</span>";

    const QString syntheseCorps = QString(
                                      "<div style='line-height:1.6;'>"
                                      "<b>Date / Heure d'ajout systeme :</b> %1<br>"
                                      "<b>Identification :</b> %2 · <b>Bloc/Etage :</b> %3 · <b>Capacite :</b> %4 places · <b>Type :</b> %5<br>"
                                      "<b>Projets realises / associes :</b> %6<br>"
                                      "<b>Employes / Responsables :</b> %7<br>"
                                      "<b>Periode planifiee :</b> %8"
                                      "</div>")
                                      .arg(dateAjoutStr.toHtmlEscaped(),
                                           nomSalle.toHtmlEscaped(),
                                           opt.has_value() ? QString("%1 / Etage %2").arg(opt->bloc).arg(opt->etage) : QString("--"))
                                      .arg(opt.has_value() ? opt->capacite : 0)
                                      .arg(opt.has_value() ? opt->type.toHtmlEscaped() : QString("--"))
                                      .arg(projetsHtml, employesHtml, periodeHtml);

    auto *headerEmbed = creerCarteEmbed(
        &dlg,
        Palette::accentGlow,
        "REGISTRE OFFICIEL & SYNTHESE COMPLETE",
        QString("Historique certifie — Salle %1 (ID #%2)").arg(nomSalle).arg(idSalle),
        QString("Edite le %1").arg(QDateTime::currentDateTime().toString("dd/MM/yyyy a HH:mm")),
        syntheseCorps,
        QString("<b>Clause de tracabilite :</b> Toutes les operations (ajout, modifications, disponibilite et affectations) "
                "engagent la responsabilite de l'administration HACKNOVA."),
        "Systeme HACKNOVA · Smart Hackathon Management");
    lay->addWidget(headerEmbed);

    const QVector<EntreeHistoriqueSalle> entries = chargerHistoriqueSQL(idSalle);

    auto *scroll = new QScrollArea(&dlg);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea { background:transparent; }");

    auto *listWidget = new QWidget(&dlg);
    listWidget->setStyleSheet("background:transparent;");
    auto *listLay = new QVBoxLayout(listWidget);
    listLay->setContentsMargins(0, 2, 6, 2);
    listLay->setSpacing(10);

    if (entries.isEmpty()) {
        listLay->addWidget(creerCarteEmbed(
            listWidget,
            Palette::texteMuted,
            "AUCUNE ENTREE",
            "Aucune activite consignee dans HISTORIQUE_SALLE",
            QString("Salle %1").arg(nomSalle),
            "Les consultations, modifications et affectations de projets s'inscrivent automatiquement dans la base Oracle.",
            "Utilisez les actions de la salle pour enrichir son journal d'activite."));
    } else {
        for (const auto &e : std::as_const(entries)) {
            QString badgeCol    = Palette::accentGlow;
            QString titreEntree = "Evenement salle";
            if (e.categorie == "AFFECTATION") {
                badgeCol = Palette::warning;
                titreEntree = "Attribution de salle & planification projet";
            } else if (e.categorie == "AJOUT") {
                badgeCol = Palette::succes;
                titreEntree = "Creation officielle de la salle";
            } else if (e.categorie == "MODIFICATION" || e.categorie == "DISPONIBILITE") {
                badgeCol = Palette::accentGlow;
                titreEntree = "Mise a jour de la salle";
            } else if (e.categorie == "CONSULTATION") {
                badgeCol = "#A78BFA";
                titreEntree = "Consultation de la fiche Oracle";
            }

            const QString engHtml = e.engagement.isEmpty()
                                        ? QString()
                                        : QString("<b>Engagement officiel :</b> %1").arg(e.engagement.toHtmlEscaped());

            listLay->addWidget(creerCarteEmbed(
                listWidget,
                badgeCol,
                e.categorie,
                titreEntree,
                e.dateHeure.toString("dd/MM/yyyy · HH:mm:ss"),
                e.detail,
                engHtml,
                QString("Reference salle : %1 (ID #%2)").arg(nomSalle.toHtmlEscaped()).arg(idSalle)));
        }
    }
    listLay->addStretch();
    scroll->setWidget(listWidget);
    lay->addWidget(scroll, 1);

    auto *btns = new QHBoxLayout;
    btns->setSpacing(10);

    auto *btnExportPDF = new QPushButton("EXPORTER L'HISTORIQUE (.PDF)", &dlg);
    btnExportPDF->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    QObject::connect(btnExportPDF, &QPushButton::clicked, &dlg,
                     [this, idSalle, nomSalle, syntheseCorps, entries, &dlg]() {
                         this->exporterHistoriqueSallePDF(idSalle, nomSalle, syntheseCorps, entries, &dlg);
                     });

    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setStyleSheet(styleBouton(Palette::accentDark, Palette::accent));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);

    btns->addWidget(btnExportPDF);
    btns->addStretch();
    btns->addWidget(btnFermer);
    lay->addLayout(btns);

    dlg.exec();
}

void salle::ouvrirCentreHistoriqueSalles()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Centre d'Historique des Salles — HACKNOVA");
    dlg.setMinimumSize(960, 660);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(14);

    lay->addWidget(creerCarteEmbed(
        &dlg,
        Palette::succes,
        "HISTORIQUE GLOBAL DES SALLES",
        "Tracabilite des salles, operations et affectations",
        QDateTime::currentDateTime().toString("dd/MM/yyyy · HH:mm"),
        "Recherchez une salle par ID, nom ou type (filtrage SQL), puis cliquez sur une salle ou sur "
        "<b>VOIR</b> pour consulter son historique complet et l'exporter en PDF."));

    auto *searchRow = new QHBoxLayout;
    searchRow->setSpacing(10);

    auto *edRecherche = new QLineEdit(&dlg);
    edRecherche->setPlaceholderText("Rechercher une salle (ID, Nom ex: A-1-01 ou Type)...");
    edRecherche->setStyleSheet(styleChamp());

    auto *btnVoirSelection = new QPushButton("VOIR L'HISTORIQUE DE LA SALLE SELECTIONNEE", &dlg);
    btnVoirSelection->setCursor(Qt::PointingHandCursor);
    btnVoirSelection->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));

    searchRow->addWidget(edRecherche, 1);
    searchRow->addWidget(btnVoirSelection);
    lay->addLayout(searchRow);

    auto *tbl = new QTableWidget(&dlg);
    tbl->setColumnCount(6);
    tbl->setHorizontalHeaderLabels({
        "ID", "Nom Salle", "Type", "Date d'ajout",
        "Projets / Evenements", "Action"
    });
    tbl->verticalHeader()->setVisible(false);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionBehavior(QAbstractItemView::SelectRows);
    tbl->setSelectionMode(QAbstractItemView::SingleSelection);
    tbl->setAlternatingRowColors(true);
    tbl->verticalHeader()->setDefaultSectionSize(42);

    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    tbl->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    tbl->setColumnWidth(5, 115);
    lay->addWidget(tbl, 1);

    auto *lblResume = new QLabel(&dlg);
    lblResume->setStyleSheet(QString("color:%1;font-size:12px;font-weight:700;").arg(Palette::texteMuted));
    lay->addWidget(lblResume);

    std::function<void()> remplirListeHistorique = [&]() {
        const QString filtre = edRecherche->text().trimmed();

        for (int r = tbl->rowCount() - 1; r >= 0; --r) {
            QWidget *w = tbl->cellWidget(r, 5);
            if (w) { tbl->removeCellWidget(r, 5); w->deleteLater(); }
        }
        tbl->setRowCount(0);

        CriteresTri crit;
        crit.nomContient = filtre;
        const QVector<Salle> trouvees = chargerSallesFiltrees(crit);
        int row = 0;

        for (const Salle &s : trouvees) {
            const QString projetsTxt = s.projetsRealises.join(", ");

            tbl->insertRow(row);
            auto *idItem = new QTableWidgetItem(QString::number(s.id));
            idItem->setData(Qt::UserRole, s.id);
            idItem->setTextAlignment(Qt::AlignCenter);
            tbl->setItem(row, 0, idItem);

            auto *nomItem = new QTableWidgetItem(s.nom);
            QFont bf = nomItem->font(); bf.setBold(true); nomItem->setFont(bf);
            tbl->setItem(row, 1, nomItem);

            tbl->setItem(row, 2, new QTableWidgetItem(s.type));

            auto *dateItem = new QTableWidgetItem(
                s.dateAjout.isValid() ? s.dateAjout.toString("dd/MM/yyyy HH:mm") : "--");
            dateItem->setTextAlignment(Qt::AlignCenter);
            tbl->setItem(row, 3, dateItem);

            const int nbEvents = compterHistoriqueSQL(s.id);
            const QString resumeProj = projetsTxt.isEmpty()
                                           ? QString("%1 evenement(s)").arg(nbEvents)
                                           : QString("%1 (%2 ev.)").arg(projetsTxt).arg(nbEvents);
            tbl->setItem(row, 4, new QTableWidgetItem(resumeProj));

            auto *cellW = new QWidget;
            auto *hl = new QHBoxLayout(cellW);
            hl->setContentsMargins(6, 3, 6, 3);
            auto *btnVoir = new QPushButton("VOIR", cellW);
            btnVoir->setCursor(Qt::PointingHandCursor);
            btnVoir->setStyleSheet(QString(
                                       "QPushButton { background:%1; color:#FFF; border:none; border-radius:6px;"
                                       "padding:4px 10px; font-size:10px; font-weight:800; }"
                                       "QPushButton:hover { background:%2; }")
                                       .arg(Palette::accent, Palette::accentDark));
            const qint64 sid = s.id;
            QObject::connect(btnVoir, &QPushButton::clicked, &dlg, [&, sid]() {
                this->ouvrirHistoriqueSalle(sid);
                remplirListeHistorique();
            });
            hl->addWidget(btnVoir);
            tbl->setCellWidget(row, 5, cellW);

            ++row;
        }

        lblResume->setText(QString("Salles affichees : %1").arg(row));
    };

    QObject::connect(edRecherche, &QLineEdit::textChanged, &dlg, [&](const QString &) {
        remplirListeHistorique();
    });

    QObject::connect(tbl, &QTableWidget::cellDoubleClicked, &dlg, [&](int r, int) {
        auto *it = tbl->item(r, 0);
        if (!it) return;
        const qint64 sid = it->data(Qt::UserRole).toLongLong();
        if (sid > 0) {
            this->ouvrirHistoriqueSalle(sid);
            remplirListeHistorique();
        }
    });

    QObject::connect(btnVoirSelection, &QPushButton::clicked, &dlg, [&]() {
        const int r = tbl->currentRow();
        if (r < 0) {
            QMessageBox::information(&dlg, "Historique", "Selectionnez d'abord une salle dans la liste.");
            return;
        }
        auto *it = tbl->item(r, 0);
        if (!it) return;
        const qint64 sid = it->data(Qt::UserRole).toLongLong();
        if (sid > 0) {
            this->ouvrirHistoriqueSalle(sid);
            remplirListeHistorique();
        }
    });

    auto *footer = new QHBoxLayout;
    footer->addStretch();
    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    footer->addWidget(btnFermer);
    lay->addLayout(footer);

    remplirListeHistorique();
    dlg.exec();
}

// ==============================================================================
// SECTION 13 : AFFECTATION INTELLIGENTE DES SALLES (100 % SQL)
// ==============================================================================

QString salle::genererMessageAutoAffectation(const Salle &s, const QDate &dDeb,
                                             const QDate &dFin, int duree,
                                             int effectif, const QString &projet) const
{
    const QString nomProj = projet.trimmed().isEmpty() ? "Session Hackathon Officielle" : projet.trimmed();
    return QString("Affectation officielle enregistree : la salle <b>%1</b> est attribuee au projet "
                   "<b>« %2 »</b> pour <b>%3 participant(s)</b> (capacite : %4 places), "
                   "du <b>%5</b> au <b>%6</b> (duree : <b>%7 jour(s)</b>).")
        .arg(s.nom.toHtmlEscaped(), nomProj.toHtmlEscaped())
        .arg(effectif).arg(s.capacite)
        .arg(dDeb.toString("dd/MM/yyyy"), dFin.toString("dd/MM/yyyy"))
        .arg(duree);
}

bool salle::affecterSalleSpecifique(const Salle &s, const QDate &dDeb, int duree,
                                    int effectif, const QString &projet,
                                    QWidget *parentDlg, QString *messageSortie,
                                    const QStringList &employes)
{
    const QDate dFin = dDeb.addDays(duree - 1);

    QDate cDeb, cFin;
    if (aChevauchementAffectationSQL(s.id, dDeb, duree, &cDeb, &cFin)) {
        QMessageBox::warning(parentDlg, "Conflit de periode",
                             QString("La salle %1 est deja reservee du %2 au %3.")
                                 .arg(s.nom,
                                      cDeb.toString("dd/MM/yyyy"),
                                      cFin.toString("dd/MM/yyyy")));
        return false;
    }

    const QString nomProjet = projet.trimmed().isEmpty()
                                  ? "Session Hackathon Officielle"
                                  : projet.trimmed();
    const QString empCsv    = employes.join(", ");

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen() || !db.transaction()) {
        signalerErreurSQL("Debut transaction affectation salle", db.lastError(), parentDlg);
        return false;
    }

    if (!upsertAffectationActiveSQL(s.id, dDeb, duree, effectif, nomProjet, empCsv)) {
        db.rollback();
        return false;
    }

    if (QDate::currentDate() >= dDeb && QDate::currentDate() <= dFin) {
        QSqlQuery u(db);
        u.prepare("UPDATE SALLE SET DISPONIBILITE = 'Indisponible' WHERE ID_SALLE = :id");
        u.bindValue(":id", QString::number(s.id), QSql::In);
        if (!u.exec()) {
            db.rollback();
            signalerErreurSQL("Mise a jour disponibilite SALLE", u.lastError(), parentDlg);
            return false;
        }
    }

    if (!db.commit()) {
        db.rollback();
        signalerErreurSQL("Validation (commit) affectation salle", db.lastError(), parentDlg);
        return false;
    }

    QString msgOfficiel = genererMessageAutoAffectation(s, dDeb, dFin, duree, effectif, nomProjet);
    if (!employes.isEmpty()) {
        msgOfficiel += QString("<br><b>Employes / Responsables affectes :</b> %1")
        .arg(employes.join(", ").toHtmlEscaped());
    }
    const QString eng = genererEngagementAdmin(s);
    enregistrerHistoriqueSQL(s.id, "AFFECTATION", msgOfficiel, eng);

    if (messageSortie) {
        *messageSortie = construireEmbedHtml(
            Palette::succes,
            "CONFIRMATION OFFICIELLE D'AFFECTATION",
            QString("Salle %1 attribuee avec succes").arg(s.nom),
            QString("Periode : %1 -> %2").arg(dDeb.toString("dd/MM/yyyy"), dFin.toString("dd/MM/yyyy")),
            msgOfficiel,
            QString("<b>Engagement officiel :</b> %1").arg(eng.toHtmlEscaped()),
            "HACKNOVA · Systeme d'affectation intelligente");
    }

    rafraichirSallesEtStats();
    return true;
}

void salle::ouvrirEspaceMetierAffectation()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Affectation intelligente & Salles correspondantes");
    dlg.setMinimumSize(1160, 780);
    dlg.resize(1220, 820);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 20, 24, 20);
    lay->setSpacing(12);

    auto *lblTitre = new QLabel(
        "<h2 style='color:#818CF8;margin:0;'>Affectation intelligente des salles</h2>"
        "<p style='color:#94A3B8;margin:4px 0 0 0;'>"
        "Parcourez l'ensemble des salles correspondantes dans un tableau large et lisible selon l'effectif et la periode, "
        "affectez directement ou lancez la recommandation automatique.</p>");
    lblTitre->setTextFormat(Qt::RichText);
    lblTitre->setWordWrap(true);
    lay->addWidget(lblTitre);

    auto *form = new QFormLayout;
    form->setSpacing(8);

    auto *edEff = new QLineEdit(&dlg);
    edEff->setPlaceholderText("Ex. 6");
    edEff->setText("5");
    edEff->setStyleSheet(styleChamp());

    auto *dtDebut = new QDateEdit(&dlg);
    dtDebut->setCalendarPopup(true);
    dtDebut->setDisplayFormat("dd/MM/yyyy");
    dtDebut->setDate(QDate::currentDate());
    dtDebut->setStyleSheet(styleChamp());

    auto *spDuree = new QSpinBox(&dlg);
    spDuree->setRange(1, 365);
    spDuree->setValue(3);
    spDuree->setStyleSheet(styleChamp());

    auto *edProjet = new QLineEdit(&dlg);
    edProjet->setPlaceholderText("Nom du projet / equipe hackathon");
    edProjet->setStyleSheet(styleChamp());

    auto *edEmployes = new QLineEdit(&dlg);
    edEmployes->setPlaceholderText("Employes / Responsables (ex: Rayen,)");
    edEmployes->setStyleSheet(styleChamp());

    form->addRow("Effectif requis :",      edEff);
    form->addRow("Date debut :",           dtDebut);
    form->addRow("Duree (jours) :",        spDuree);
    form->addRow("Projet / Equipe :",      edProjet);
    form->addRow("Employes associes :",    edEmployes);
    lay->addLayout(form);

    auto *actionBar = new QHBoxLayout;
    actionBar->setSpacing(10);

    auto *btnListerDispo = new QPushButton("Lister les salles disponibles", &dlg);
    btnListerDispo->setStyleSheet(styleBouton(Palette::accent, Palette::accentDark));

    auto *btnRecommander = new QPushButton("Recommander & affecter la meilleure", &dlg);
    btnRecommander->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));

    auto *lblCompteurCorrespondantes = new QLabel("0 salle correspondante", &dlg);
    lblCompteurCorrespondantes->setStyleSheet(
        QString("background:%1; color:%2; border:1px solid %3; border-radius:8px; "
                "padding:6px 12px; font-weight:800; font-size:11px;")
            .arg(Palette::carteAlt, Palette::accentGlow, Palette::bordure));

    actionBar->addWidget(btnListerDispo);
    actionBar->addWidget(btnRecommander);
    actionBar->addStretch();
    actionBar->addWidget(lblCompteurCorrespondantes);
    lay->addLayout(actionBar);

    auto *navCard = new QFrame(&dlg);
    navCard->setStyleSheet(styleCarte());
    auto *navCardLay = new QVBoxLayout(navCard);
    navCardLay->setContentsMargins(14, 12, 14, 12);
    navCardLay->setSpacing(8);

    auto *lblListeTitle = new QLabel("<b>SALLES CORRESPONDANTES (VUE COMPLETE) :</b>");
    lblListeTitle->setStyleSheet(QString("color:%1;font-size:12px;letter-spacing:0.5px;").arg(Palette::accentGlow));
    navCardLay->addWidget(lblListeTitle);

    auto *tblDispo = new QTableWidget(&dlg);
    tblDispo->setColumnCount(7);
    tblDispo->setHorizontalHeaderLabels({
        "ID", "Nom Salle", "Bloc / Étage", "Type", "Capacité", "Écart", "Actions"
    });
    tblDispo->verticalHeader()->setVisible(false);
    tblDispo->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tblDispo->setSelectionBehavior(QAbstractItemView::SelectRows);
    tblDispo->setAlternatingRowColors(true);
    tblDispo->setMinimumHeight(290);
    tblDispo->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    tblDispo->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    tblDispo->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tblDispo->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    tblDispo->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    tblDispo->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    tblDispo->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    tblDispo->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    tblDispo->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    tblDispo->setColumnWidth(6, 235);
    tblDispo->verticalHeader()->setDefaultSectionSize(44);
    navCardLay->addWidget(tblDispo, 1);

    lay->addWidget(navCard, 1);

    auto *lblEmbedSortie = new QLabel(&dlg);
    lblEmbedSortie->setTextFormat(Qt::RichText);
    lblEmbedSortie->setWordWrap(true);
    lblEmbedSortie->setMaximumHeight(150);
    lblEmbedSortie->setText(construireEmbedHtml(
        Palette::accentGlow,
        "ASSISTANT D'AFFECTATION",
        "Selection des espaces disponibles",
        "Pret",
        "Renseignez l'effectif et la periode souhaitee pour afficher toutes les salles eligibles et proceder a l'affectation officielle."));
    lay->addWidget(lblEmbedSortie);

    auto lireParams = [&](int &effectif, QDate &dDeb, int &dur) -> bool {
        bool ok = false;
        effectif = edEff->text().trimmed().toInt(&ok);
        if (!ok || effectif <= 0) {
            QMessageBox::warning(&dlg, "Affectation", "Saisissez un effectif strictement positif.");
            return false;
        }
        dDeb = dtDebut->date();
        dur  = spDuree->value();
        return true;
    };

    auto calculerCandidates = [&](int effectif, const QDate &dDeb, int dur) -> QVector<Salle> {
        QVector<Salle> candidates;
        CriteresTri crit;
        crit.capaciteMin = effectif;
        const QVector<Salle> toutes = chargerSallesFiltrees(crit);
        for (const Salle &s : toutes) {
            const bool conflit = aChevauchementAffectationSQL(s.id, dDeb, dur);
            if (!conflit && s.estDisponible()) {
                candidates.append(s);
            }
        }
        std::sort(candidates.begin(), candidates.end(), [effectif](const Salle &a, const Salle &b) {
            const int mA = a.capacite - effectif;
            const int mB = b.capacite - effectif;
            if (mA != mB) return mA < mB;
            return a.id < b.id;
        });
        return candidates;
    };

    std::function<void()> remplirListeDispo = [&]() {
        int effectif = 0, dur = 0;
        QDate dDeb;
        if (!lireParams(effectif, dDeb, dur)) return;

        for (int r = tblDispo->rowCount() - 1; r >= 0; --r) {
            QWidget *w = tblDispo->cellWidget(r, 6);
            if (w) { tblDispo->removeCellWidget(r, 6); w->deleteLater(); }
        }
        tblDispo->setRowCount(0);

        const QVector<Salle> candidates = calculerCandidates(effectif, dDeb, dur);
        lblCompteurCorrespondantes->setText(
            QString("%1 salle(s) correspondante(s)").arg(candidates.size()));

        int row = 0;
        for (const Salle &s : candidates) {
            tblDispo->insertRow(row);

            auto *itId = new QTableWidgetItem(QString::number(s.id));
            itId->setTextAlignment(Qt::AlignCenter);
            tblDispo->setItem(row, 0, itId);

            auto *itNom = new QTableWidgetItem(s.nom);
            QFont fBold = itNom->font();
            fBold.setBold(true);
            itNom->setFont(fBold);
            tblDispo->setItem(row, 1, itNom);

            const QString blocEtage = s.bloc.isEmpty()
                                          ? QString("Étage %1").arg(s.etage)
                                          : QString("%1 · Étage %2").arg(s.bloc).arg(s.etage);
            auto *itBloc = new QTableWidgetItem(blocEtage);
            itBloc->setTextAlignment(Qt::AlignCenter);
            tblDispo->setItem(row, 2, itBloc);

            tblDispo->setItem(row, 3, new QTableWidgetItem(s.type));

            auto *itCap = new QTableWidgetItem(QString("%1 places").arg(s.capacite));
            itCap->setTextAlignment(Qt::AlignCenter);
            tblDispo->setItem(row, 4, itCap);

            auto *itEcart = new QTableWidgetItem(QString("+%1").arg(s.capacite - effectif));
            itEcart->setTextAlignment(Qt::AlignCenter);
            tblDispo->setItem(row, 5, itEcart);

            auto *cellW = new QWidget;
            auto *hl = new QHBoxLayout(cellW);
            hl->setContentsMargins(6, 3, 6, 3);
            hl->setSpacing(6);

            auto *btnAff = new QPushButton("AFFECTER", cellW);
            btnAff->setCursor(Qt::PointingHandCursor);
            btnAff->setStyleSheet(QString(
                                      "QPushButton { background:%1; color:#FFF; border:none; border-radius:5px;"
                                      "padding:5px 10px; font-size:10px; font-weight:800; }"
                                      "QPushButton:hover { background:%2; }")
                                      .arg(Palette::succesDark, Palette::succes));

            auto *btnHist = new QPushButton("HISTORIQUE", cellW);
            btnHist->setCursor(Qt::PointingHandCursor);
            btnHist->setStyleSheet(QString(
                                       "QPushButton { background:%1; color:#F1F5F9; border:1px solid %2;"
                                       "border-radius:5px; padding:5px 10px; font-size:10px; font-weight:800; }"
                                       "QPushButton:hover { background:%2; }")
                                       .arg(Palette::carteAlt, Palette::bordure));

            const qint64 sid = s.id;
            QObject::connect(btnAff, &QPushButton::clicked, &dlg, [&, s, effectif, dDeb, dur]() {
                QString embedSortie;
                const QStringList empList = parserListeVirgule(edEmployes->text());
                if (affecterSalleSpecifique(s, dDeb, dur, effectif, edProjet->text(), &dlg, &embedSortie, empList)) {
                    lblEmbedSortie->setText(embedSortie);
                    QMessageBox::information(&dlg, "Confirmation Officielle", embedSortie);
                    remplirListeDispo();
                }
            });

            QObject::connect(btnHist, &QPushButton::clicked, &dlg, [this, sid]() {
                this->ouvrirHistoriqueSalle(sid);
            });

            hl->addWidget(btnAff);
            hl->addWidget(btnHist);
            tblDispo->setCellWidget(row, 6, cellW);
            ++row;
        }

        if (candidates.isEmpty()) {
            lblEmbedSortie->setText(construireEmbedHtml(
                Palette::danger,
                "AUCUNE DISPONIBILITE",
                "Aucun espace eligible trouve",
                QString("Effectif : %1 · Duree : %2 j").arg(effectif).arg(dur),
                "Aucune salle disponible sans conflit de periode ne correspond a cet effectif. "
                "Ajustez la date, la duree ou l'effectif requis."));
        } else {
            lblEmbedSortie->setText(construireEmbedHtml(
                Palette::accentGlow,
                "RESULTATS D'ELIGIBILITE",
                QString("%1 salle(s) correspondante(s) affichee(s)").arg(candidates.size()),
                QString("Effectif : %1 · Debut : %2").arg(effectif).arg(dDeb.toString("dd/MM/yyyy")),
                "Cliquez sur <b>AFFECTER</b> pour valider l'attribution officielle d'une salle ou sur "
                "<b>HISTORIQUE</b> pour consulter son registre complet."));
        }
    };

    QObject::connect(btnListerDispo, &QPushButton::clicked, &dlg, remplirListeDispo);

    QObject::connect(btnRecommander, &QPushButton::clicked, &dlg, [&]() {
        int effectif = 0, dur = 0;
        QDate dDeb;
        if (!lireParams(effectif, dDeb, dur)) return;

        const QVector<Salle> candidates = calculerCandidates(effectif, dDeb, dur);
        if (candidates.isEmpty()) {
            QMessageBox::warning(&dlg, "Affectation",
                                 "Aucune salle disponible sans conflit pour cette periode et cet effectif.");
            return;
        }

        const Salle &best = candidates.first();
        QString embedSortie;
        const QStringList empList = parserListeVirgule(edEmployes->text());
        if (affecterSalleSpecifique(best, dDeb, dur, effectif, edProjet->text(), &dlg, &embedSortie, empList)) {
            lblEmbedSortie->setText(embedSortie);
            QMessageBox::information(&dlg, "Recommandation Officielle Validee", embedSortie);
            remplirListeDispo();
        }
    });

    auto *footerBtns = new QHBoxLayout;
    footerBtns->addStretch();
    auto *btnFermer = new QPushButton("FERMER", &dlg);
    btnFermer->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    footerBtns->addWidget(btnFermer);
    lay->addLayout(footerBtns);

    remplirListeDispo();
    dlg.exec();
}

// ==============================================================================
// SECTION 14 : EXPORT PDF PERSONNALISÉ (TABLEAU DES SALLES)
// ==============================================================================

void salle::ouvrirDialogueExport()
{
    QDialog dlg(this);
    dlg.setWindowTitle("Exporter les salles en PDF");
    dlg.setMinimumSize(620, 720);
    dlg.setStyleSheet(QString("QDialog { background:%1; } QLabel { color:%2; }")
                          .arg(Palette::carte, Palette::texte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(24, 24, 24, 24);
    lay->setSpacing(14);

    auto *titre = new QLabel(QString(
                                 "<div style='font-size:20px;font-weight:900;color:%1;'>Export PDF personnalise</div>"
                                 "<div style='font-size:11px;color:%2;'>Choisissez la portee, les colonnes et la mise en page.</div>")
                                 .arg(Palette::accentGlow, Palette::texteMuted));
    titre->setTextFormat(Qt::RichText);
    lay->addWidget(titre);

    auto *form = new QFormLayout;
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignLeft);

    auto *cbPortee = new QComboBox;
    cbPortee->addItems({"Toutes les salles",
                        "Resultats actuellement affiches",
                        "Salles selectionnees dans le tableau"});
    cbPortee->setStyleSheet(styleChamp());
    form->addRow("Portee :", cbPortee);

    auto *edTitre   = new QLineEdit("Liste des salles HACKNOVA");
    auto *edSous    = new QLineEdit("Rapport genere le " + QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm"));
    auto *edEnTete  = new QLineEdit("HACKNOVA — Smart Hackathon Management");
    auto *edPied    = new QLineEdit("Document confidentiel — HACKNOVA");
    for (auto *e : {edTitre, edSous, edEnTete, edPied}) e->setStyleSheet(styleChamp());
    form->addRow("Titre :",        edTitre);
    form->addRow("Sous-titre :",   edSous);
    form->addRow("En-tete :",      edEnTete);
    form->addRow("Pied de page :", edPied);

    auto *cbOrient = new QComboBox;
    cbOrient->addItems({"Portrait", "Paysage"});
    cbOrient->setStyleSheet(styleChamp());
    form->addRow("Orientation :", cbOrient);

    auto *colsBox = new QGroupBox("Colonnes a afficher");
    colsBox->setStyleSheet(QString(
                               "QGroupBox { color:%1; font-weight:800; font-size:12px;"
                               "border:1px solid %2; border-radius:8px; margin-top:10px; padding-top:14px; }"
                               "QGroupBox::title { subcontrol-origin: margin; left:12px; padding:0 6px; }")
                               .arg(Palette::accentGlow, Palette::bordure));
    auto *colsLay = new QGridLayout(colsBox);
    colsLay->setSpacing(6);

    auto *ckID  = new QCheckBox("ID");            ckID->setChecked(true);
    auto *ckNom = new QCheckBox("Nom");           ckNom->setChecked(true);
    auto *ckCap = new QCheckBox("Capacite");      ckCap->setChecked(true);
    auto *ckTyp = new QCheckBox("Type");          ckTyp->setChecked(true);
    auto *ckDis = new QCheckBox("Disponibilite"); ckDis->setChecked(true);
    auto *ckBlc = new QCheckBox("Bloc");          ckBlc->setChecked(true);
    auto *ckEtg = new QCheckBox("Etage");         ckEtg->setChecked(true);
    for (auto *c : {ckID, ckNom, ckCap, ckTyp, ckDis, ckBlc, ckEtg})
        c->setStyleSheet(QString("QCheckBox { color:%1; font-size:12px; }").arg(Palette::texte));
    colsLay->addWidget(ckID,  0, 0); colsLay->addWidget(ckNom, 0, 1);
    colsLay->addWidget(ckCap, 0, 2); colsLay->addWidget(ckTyp, 0, 3);
    colsLay->addWidget(ckDis, 1, 0); colsLay->addWidget(ckBlc, 1, 1);
    colsLay->addWidget(ckEtg, 1, 2);

    auto *ckNum = new QCheckBox("Numerotation des pages (1/2, 2/2, ...)");
    ckNum->setChecked(true);
    ckNum->setStyleSheet(QString("QCheckBox { color:%1; font-size:12px; }").arg(Palette::texte));
    colsLay->addWidget(ckNum, 2, 0, 1, 4);

    lay->addLayout(form);
    lay->addWidget(colsBox);
    lay->addStretch();

    auto *btns = new QHBoxLayout;
    auto *btnAnnuler = new QPushButton("Annuler");
    btnAnnuler->setStyleSheet(styleBouton(Palette::carteAlt, Palette::bordure, "color:#F1F5F9;"));
    auto *btnExporter = new QPushButton("Exporter en PDF");
    btnExporter->setStyleSheet(styleBouton(Palette::succesDark, Palette::succes));
    btns->addStretch();
    btns->addWidget(btnAnnuler);
    btns->addWidget(btnExporter);
    lay->addLayout(btns);

    QObject::connect(btnAnnuler, &QPushButton::clicked, &dlg, &QDialog::reject);

    QObject::connect(btnExporter, &QPushButton::clicked, [&]() {
        OptionsExportPDF opt;
        opt.portee           = static_cast<OptionsExportPDF::Portee>(cbPortee->currentIndex());
        opt.titre            = edTitre->text().trimmed();
        opt.sousTitre        = edSous->text().trimmed();
        opt.enTete           = edEnTete->text().trimmed();
        opt.piedDePage       = edPied->text().trimmed();
        opt.paysage          = (cbOrient->currentIndex() == 1);
        opt.numeroterPages   = ckNum->isChecked();
        opt.afficherID       = ckID->isChecked();
        opt.afficherNom      = ckNom->isChecked();
        opt.afficherCapacite = ckCap->isChecked();
        opt.afficherType     = ckTyp->isChecked();
        opt.afficherDispo    = ckDis->isChecked();
        opt.afficherBloc     = ckBlc->isChecked();
        opt.afficherEtage    = ckEtg->isChecked();

        QVector<Salle> salles;
        if (opt.portee == OptionsExportPDF::ToutesLesDonnees) {
            salles = chargerSallesFiltrees(CriteresTri{});
        } else if (opt.portee == OptionsExportPDF::ResultatsFiltres) {
            salles = chargerSallesSelectionnees(idsSallesAffichees());
        } else {
            QSet<int> rows;
            if (ui->tableSalles) {
                for (auto *it : ui->tableSalles->selectedItems()) {
                    rows.insert(it->row());
                }
            }
            QVector<qint64> ids;
            for (int r : std::as_const(rows)) {
                auto *it = ui->tableSalles ? ui->tableSalles->item(r, 0) : nullptr;
                if (it) ids.append(it->text().toLongLong());
            }
            salles = chargerSallesSelectionnees(ids);
        }

        if (salles.isEmpty()) {
            QMessageBox::information(&dlg, "Export PDF", "Aucune salle a exporter.");
            return;
        }

        const QString chemin = QFileDialog::getSaveFileName(
            &dlg, "Enregistrer le PDF",
            QString("salles_%1.pdf").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss")),
            "Fichiers PDF (*.pdf)");
        if (chemin.isEmpty()) return;

        QPrinter printer(QPrinter::ScreenResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(chemin);
        printer.setPageOrientation(opt.paysage ? QPageLayout::Landscape : QPageLayout::Portrait);
        printer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);

        QString html = QString(
            "<html><head><meta charset='utf-8'/><style>"
            "body { font-family:'Segoe UI', Arial, sans-serif; font-size:11pt; color:#1E293B; margin:0; }"
            "h1 { color:#4338CA; font-size:22pt; margin:0 0 4px 0; padding:0; }"
            "h2 { color:#64748B; font-size:12pt; font-weight:normal; margin:0 0 16px 0; padding:0; }"
            ".entete { color:#94A3B8; font-size:9pt; text-align:right; margin-bottom:8px; }"
            ".pied { color:#94A3B8; font-size:9pt; text-align:center; margin-top:16px; }"
            "table { border-collapse:collapse; width:100%; margin-top:8px; table-layout:fixed; }"
            "th { background:#1E1B4B; color:#FFFFFF; padding:8px 10px; text-align:left; font-size:10pt; font-weight:bold; border:none; }"
            "td { border-bottom:1px solid #E2E8F0; padding:6px 10px; font-size:10pt; vertical-align:middle; word-wrap:break-word; }"
            "tr { page-break-inside: avoid; }"
            "tr:nth-child(even) td { background:#F8FAFC; }"
            ".dispo { color:#059669; font-weight:bold; }"
            ".indispo { color:#B91C1C; font-weight:bold; }"
            "</style></head><body>");

        if (!opt.enTete.isEmpty())
            html += QString("<div class='entete'>%1</div>").arg(opt.enTete.toHtmlEscaped());
        html += QString("<h1>%1</h1>").arg(opt.titre.toHtmlEscaped());
        if (!opt.sousTitre.isEmpty())
            html += QString("<h2>%1</h2>").arg(opt.sousTitre.toHtmlEscaped());

        html += "<table><thead><tr>";
        if (opt.afficherID)       html += "<th style='width:8%;'>ID</th>";
        if (opt.afficherNom)      html += "<th style='width:16%;'>Nom</th>";
        if (opt.afficherBloc)     html += "<th style='width:8%;'>Bloc</th>";
        if (opt.afficherEtage)    html += "<th style='width:8%;'>Etage</th>";
        if (opt.afficherCapacite) html += "<th style='width:12%;'>Capacite</th>";
        if (opt.afficherType)     html += "<th style='width:24%;'>Type</th>";
        if (opt.afficherDispo)    html += "<th style='width:14%;'>Disponibilite</th>";
        html += "</tr></thead><tbody>";

        for (const Salle &s : std::as_const(salles)) {
            html += "<tr>";
            if (opt.afficherID)       html += QString("<td>%1</td>").arg(s.id);
            if (opt.afficherNom)      html += QString("<td>%1</td>").arg(s.nom.toHtmlEscaped());
            if (opt.afficherBloc)     html += QString("<td>%1</td>").arg(s.bloc.toHtmlEscaped());
            if (opt.afficherEtage)    html += QString("<td>%1</td>").arg(s.etage);
            if (opt.afficherCapacite) html += QString("<td>%1</td>").arg(s.capacite);
            if (opt.afficherType)     html += QString("<td>%1</td>").arg(s.type.toHtmlEscaped());
            if (opt.afficherDispo) {
                const QString cls = s.estDisponible() ? "dispo" : "indispo";
                html += QString("<td class='%1'>%2</td>").arg(cls, s.disponibilite.toHtmlEscaped());
            }
            html += "</tr>";
        }
        html += "</tbody></table>";

        if (!opt.piedDePage.isEmpty())
            html += QString("<div class='pied'>%1</div>").arg(opt.piedDePage.toHtmlEscaped());

        html += "</body></html>";

        QTextDocument doc;
        doc.setHtml(html);
        doc.setDocumentMargin(0);

        const QRectF pageRect = printer.pageLayout().paintRectPixels(printer.resolution());
        doc.setPageSize(QSizeF(pageRect.width(), pageRect.height()));

        if (!opt.numeroterPages) {
            doc.print(&printer);
        } else {
            QPainter painter;
            if (!painter.begin(&printer)) {
                QMessageBox::warning(&dlg, "Export PDF",
                                     "Impossible de demarrer l'impression PDF.");
                return;
            }

            QAbstractTextDocumentLayout *layout = doc.documentLayout();
            int nbPages = 1;
            if (layout) {
                const qreal docH  = layout->documentSize().height();
                const qreal pageH = pageRect.height();
                nbPages = qMax(1, int(std::ceil(docH / pageH)));
            }

            const qreal footerH = 24.0;

            for (int page = 0; page < nbPages; ++page) {
                if (page > 0) printer.newPage();

                painter.save();
                painter.translate(0, -page * pageRect.height());

                if (layout) {
                    QAbstractTextDocumentLayout::PaintContext ctx;
                    ctx.clip = QRectF(0, page * pageRect.height(),
                                      pageRect.width(), pageRect.height());
                    layout->draw(&painter, ctx);
                }
                painter.restore();

                painter.save();
                QFont f = painter.font();
                f.setFamily("Segoe UI");
                f.setPointSizeF(9.0);
                painter.setFont(f);
                painter.setPen(QColor("#94A3B8"));

                const QString txt = QString("Page %1 / %2").arg(page + 1).arg(nbPages);
                QRectF footerRect(pageRect.left(),
                                  pageRect.bottom() - footerH,
                                  pageRect.width(),
                                  footerH);
                painter.drawText(footerRect, Qt::AlignCenter, txt);
                painter.restore();
            }

            painter.end();
        }

        QMessageBox::information(&dlg, "Export PDF",
                                 QString("%1 salle(s) exportee(s) vers :\n%2").arg(salles.size()).arg(chemin));
        dlg.accept();
    });

    dlg.exec();
}

// ==============================================================================
// SECTION 15 : NAVIGATION, AUTHENTIFICATION & THÈME SOMBRE
// ==============================================================================

void salle::allerPage(int index)
{
    if (!ui || !ui->stackedWidget) return;
    if (index < 0 || index >= ui->stackedWidget->count()) return;
    ui->stackedWidget->setCurrentIndex(index);
    QWidget *w = ui->stackedWidget->currentWidget();
    if (w) {
        if (auto *sa = w->findChild<QScrollArea*>()) {
            sa->verticalScrollBar()->setValue(0);
        }
    }
    if (index == 2) {
        rafraichirSallesEtStats();
    }
}

void salle::goLogin()  { allerPage(0); }
void salle::goSalles() { allerPage(2); }

void salle::connecterLogin()
{
    if (ui->pushButtonConnexion) {
        QObject::connect(ui->pushButtonConnexion, &QPushButton::clicked,
                         this, &salle::onConnexion);
    }
    if (ui->lineEditMotDePasse) {
        QObject::connect(ui->lineEditMotDePasse, &QLineEdit::returnPressed,
                         this, &salle::onConnexion);
    }
    if (ui->lineEditIdentifiant) {
        QObject::connect(ui->lineEditIdentifiant, &QLineEdit::returnPressed, this, [this]() {
            if (ui->lineEditMotDePasse) ui->lineEditMotDePasse->setFocus();
        });
    }
    if (ui->checkBoxSouvenir && ui->lineEditMotDePasse) {
        QObject::connect(ui->checkBoxSouvenir, &QCheckBox::toggled, this, [this](bool checked) {
            ui->lineEditMotDePasse->setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
        });
    }
}

void salle::onConnexion()
{
    if (!ui->lineEditIdentifiant || !ui->lineEditMotDePasse) return;

    const QString user = ui->lineEditIdentifiant->text().trimmed();
    const QString pass = ui->lineEditMotDePasse->text();

    if (user.isEmpty() || pass.isEmpty()) {
        QMessageBox::warning(this, "Connexion echouee",
                             "Nom d'utilisateur ou mot de passe incorrect.");
        if (user.isEmpty()) ui->lineEditIdentifiant->setFocus();
        else                ui->lineEditMotDePasse->setFocus();
        return;
    }

    QSqlDatabase db = dbHacknova();
    if (!db.isValid() || !db.isOpen()) {
        signalerErreurSQL("Connexion utilisateur", db.lastError(), this);
        return;
    }

    QSqlQuery q(db);
    q.prepare("SELECT NOM_UTILISATEUR, ACTIF FROM UTILISATEURS "
              "WHERE UPPER(TRIM(NOM_UTILISATEUR)) = UPPER(TRIM(:u)) "
              "  AND MOT_DE_PASSE_HASH = :p");
    q.bindValue(":u", user, QSql::In);
    q.bindValue(":p", pass, QSql::In);

    if (!q.exec()) {
        signalerErreurSQL("Verification identifiants", q.lastError(), this);
        return;
    }

    if (q.next()) {
        const QString actif = q.value(1).toString().trimmed().toUpper();
        if (actif == "O") {
            q.finish();
            ui->lineEditMotDePasse->clear();
            goSalles();
            return;
        }
        QMessageBox::warning(this, "Connexion refusee", "Ce compte est inactif.");
        q.finish();
        return;
    }

    q.finish();
    QMessageBox::warning(this, "Connexion echouee",
                         "Nom d'utilisateur ou mot de passe incorrect.");
    ui->lineEditMotDePasse->setFocus();
    ui->lineEditMotDePasse->selectAll();
}

void salle::connecterNavigation()
{
    if (ui->sallesPage_btnSalles) {
        QObject::connect(ui->sallesPage_btnSalles, &QPushButton::clicked, this, &salle::goSalles);
    }
    if (ui->sallesPage_btnNotifications) {
        QObject::connect(ui->sallesPage_btnNotifications, &QPushButton::clicked, this, &salle::onNotifications);
    }
    if (ui->sallesPage_btnProfil) {
        QObject::connect(ui->sallesPage_btnProfil, &QPushButton::clicked, this, &salle::onProfil);
    }
    if (ui->sallesPage_btnDeconnexion) {
        QObject::connect(ui->sallesPage_btnDeconnexion, &QPushButton::clicked, this, &salle::onDeconnexion);
    }
}

void salle::connecterChatbot()
{
}

void salle::onEnvoyerQuestion()
{
}

static void afficherDialogue(QWidget *parent, const QString &titre, const QString &html)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(titre);
    dlg.setMinimumSize(500, 400);
    dlg.setStyleSheet(QString("QDialog { background:%1; }").arg(Palette::carte));

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(20, 20, 20, 20);

    auto *txt = new QTextBrowser;
    txt->setHtml(html);
    txt->setOpenExternalLinks(true);
    txt->setStyleSheet(QString("QTextBrowser { background:%1; color:%2; "
                               "border:1px solid %3; border-radius:8px; padding:10px; font-size:13px; }")
                           .arg(Palette::carteAlt, Palette::texte, Palette::bordure));
    lay->addWidget(txt, 1);

    auto *btn = new QPushButton("FERMER");
    btn->setMinimumHeight(32);
    btn->setStyleSheet(salle::styleBouton(Palette::accentDark, Palette::accent));
    QObject::connect(btn, &QPushButton::clicked, &dlg, &QDialog::accept);
    lay->addWidget(btn, 0, Qt::AlignRight);

    dlg.exec();
}

void salle::onNotifications()
{
    afficherDialogue(this, "Notifications", R"(
        <div style='color:#F1F5F9;font-family:Segoe UI;font-size:13px;'>
        <p style='color:#818CF8;font-weight:800;'>Notification</p>
        <p style='color:#94A3B8;'>Aucune notification disponible.</p>
        </div>
    )");
}

void salle::onProfil()
{
    afficherDialogue(this, "Profil utilisateur", R"(
        <div style='color:#F1F5F9;text-align:center;font-family:Segoe UI;'>
        <h1 style='color:#818CF8;'>HN</h1>
        <h2>Utilisateur</h2>
        <p style='color:#94A3B8;'><b>Role :</b> Administrateur</p>
        <p style='color:#94A3B8;'><b>Statut :</b> <span style='color:#34D399;'>Actif</span></p>
        <hr/>
        <p style='color:#64748B;font-size:11px;'>HACKNOVA — Smart Hackathon Management</p>
        </div>
    )");
}

void salle::onDeconnexion()
{
    if (QMessageBox::question(this, "Deconnexion",
                              "Voulez-vous vous deconnecter ?",
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;
    if (ui->lineEditIdentifiant) ui->lineEditIdentifiant->clear();
    if (ui->lineEditMotDePasse)  ui->lineEditMotDePasse->clear();
    if (ui->checkBoxSouvenir)    ui->checkBoxSouvenir->setChecked(false);
    goLogin();
}

void salle::appliquerThemeSombre()
{
    this->setStyleSheet(R"(
QMainWindow, QWidget#centralWidget, QWidget#pageLogin, QWidget#pageSalles,
QScrollArea, QWidget#scrollSallesContent { background-color:#0B0F1A; }
QWidget { color:#F1F5F9; font-family:'Segoe UI','Arial',sans-serif; font-size:13px; }
QToolTip { background-color:#1E1B4B; color:#FFFFFF; border:1px solid #818CF8;
           border-radius:6px; padding:6px 10px; }

QScrollBar:vertical { background:#0B0F1A; width:10px; }
QScrollBar::handle:vertical { background:#334155; min-height:40px; border-radius:5px; }
QScrollBar::handle:vertical:hover { background:#475569; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height:0; }

QFrame#frameLoginBrand { background-color:#1E1B4B; border:1px solid #4338CA;
    border-top-left-radius:20px; border-bottom-left-radius:20px; }
QFrame#frameLoginCard  { background-color:#111827; border:1px solid #334155;
    border-top-right-radius:20px; border-bottom-right-radius:20px; }
QLabel#labelLoginLogo { background-color:#4338CA; color:#FFFFFF; border-radius:60px;
    font-size:44px; font-weight:900; }
QLabel#labelLoginBrandTitle { color:#FFFFFF; font-size:28px; font-weight:900; letter-spacing:2px; }
QLabel#labelLoginBrandSub   { color:#A5B4FC; font-size:11px; font-weight:800; letter-spacing:1.5px; }
QLabel#labelLoginBrandSlogan{ color:#E0E7FF; font-size:13px; }
QLabel#labelLoginBrandTeam  { color:#818CF8; font-size:10px; font-weight:800; letter-spacing:1px; }
QLabel#labelLoginTitle      { color:#F1F5F9; font-size:24px; font-weight:900; }
QLabel#labelLoginField, QLabel#labelLoginField2 { color:#A5B4FC; font-size:11px; font-weight:800; letter-spacing:1px; }
QLineEdit#lineEditIdentifiant, QLineEdit#lineEditMotDePasse {
    background-color:#1E293B; color:#F1F5F9; border:1px solid #334155;
    border-radius:8px; padding:0 12px; font-size:14px; }
QLineEdit#lineEditIdentifiant:focus, QLineEdit#lineEditMotDePasse:focus { border:1px solid #818CF8; }
QCheckBox#checkBoxSouvenir { color:#94A3B8; font-size:12px; }
QPushButton#pushButtonConnexion { background-color:#4338CA; color:#FFFFFF; border:none;
    border-radius:8px; font-size:14px; font-weight:900; }
QPushButton#pushButtonConnexion:hover { background-color:#3730A3; }
QLabel#labelLoginFooter { color:#818CF8; font-size:12px; font-weight:bold; }

QFrame#frameNavbar, QFrame#sallesPage_frameNavbar { background-color:#111827;
    border:1px solid #334155; border-radius:12px; }
QLabel#labelNavLogo, QLabel#sallesPage_labelNavLogo { background-color:#4338CA; color:#FFFFFF;
    border-radius:8px; font-size:18px; font-weight:900; }
QLabel#labelNavBrand, QLabel#sallesPage_labelNavBrand { color:#FFFFFF; font-size:14px;
    font-weight:900; letter-spacing:1.5px; }
QLabel#labelNavSub, QLabel#sallesPage_labelNavSub { color:#A5B4FC; font-size:9px; font-weight:800; }

QPushButton#sallesPage_btnSalles, QPushButton#sallesPage_btnNotifications,
QPushButton#sallesPage_btnProfil {
    background-color:transparent; color:#CBD5E1; border:none; border-radius:6px;
    font-size:10px; font-weight:800; padding:6px 8px; }
QPushButton#sallesPage_btnSalles:hover, QPushButton#sallesPage_btnNotifications:hover,
QPushButton#sallesPage_btnProfil:hover {
    background-color:#1E293B; color:#FFFFFF; }
QPushButton#sallesPage_btnSalles {
    background-color:#4338CA; color:#FFFFFF; border-bottom:2px solid #A5B4FC; }
QPushButton#sallesPage_btnDeconnexion {
    background-color:#DC2626; color:#FFFFFF; border:none; border-radius:6px;
    font-size:10px; font-weight:800; padding:6px 8px; }
QPushButton#sallesPage_btnDeconnexion:hover {
    background-color:#B91C1C; }

QLabel#labelTitleSalles { color:#F1F5F9; font-size:22px; font-weight:900; }
QLabel#labelSubtitleSalles { color:#94A3B8; font-size:13px; }
QLabel#labelFooterSalles { color:#64748B; font-size:11px; }

QFrame#cardFormSalles, QFrame#cardTableSalles, QFrame#sallesPage_cardStats {
    background-color:#111827; border:1px solid #334155; border-radius:12px; }
QLabel#labelFormTitle, QLabel#sallesPage_labelStatsTitle {
    color:#818CF8; font-size:14px; font-weight:800; }
QLabel#labelSalleID, QLabel#labelSalleBloc, QLabel#labelSalleEtage, QLabel#labelSalleNumero,
QLabel#labelSalleCapacite, QLabel#labelSalleType, QLabel#labelSalleDispo {
    color:#CBD5E1; font-size:12px; font-weight:bold; }

QLineEdit, QComboBox, QSpinBox, QDateEdit {
    background-color:#1E293B; color:#F1F5F9; border:1px solid #334155;
    border-radius:6px; padding:4px 8px; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDateEdit:focus {
    border:1px solid #818CF8; }
QComboBox QAbstractItemView {
    background-color:#1E293B; color:#F1F5F9; selection-background-color:#4338CA;
    border:1px solid #334155; }

QPushButton#btnAjouterSalle { background-color:#4338CA; color:#FFFFFF; border:none;
    border-radius:6px; font-weight:800; font-size:11px; }
QPushButton#btnAjouterSalle:hover { background-color:#3730A3; }
QPushButton#btnAnnuler { background-color:#1E293B; color:#F1F5F9; border:1px solid #334155;
    border-radius:6px; font-weight:800; font-size:11px; }
QPushButton#btnAnnuler:hover { background-color:#334155; }
QPushButton#btnRechercherSalle { background-color:#059669; color:#FFFFFF; border:none;
    border-radius:6px; font-weight:800; font-size:11px; }
QPushButton#btnRechercherSalle:hover { background-color:#047857; }
QPushButton#btnExporterSalle { background-color:#4338CA; color:#FFFFFF; border:none;
    border-radius:6px; font-weight:800; font-size:11px; }
QPushButton#btnExporterSalle:hover { background-color:#3730A3; }

QTableWidget { background-color:#111827; alternate-background-color:#172033;
    color:#F1F5F9; gridline-color:#334155; border:1px solid #334155; border-radius:8px; }
QTableWidget::item:selected { background-color:#4338CA; color:#FFFFFF; }
QHeaderView::section { background-color:#1E1B4B; color:#E0E7FF; padding:6px;
    border:none; border-right:1px solid #334155; font-weight:800; font-size:11px; }

QDialog { background-color:#111827; color:#F1F5F9; }
QDialog QLabel { color:#F1F5F9; }
QDialog QGroupBox { color:#818CF8; font-weight:800; font-size:12px;
    border:1px solid #334155; border-radius:8px; margin-top:10px; padding-top:14px; }
QDialog QGroupBox::title { subcontrol-origin: margin; left:12px; padding:0 6px; }
QDialog QCheckBox { color:#F1F5F9; }
QMessageBox { background-color:#111827; color:#F1F5F9; }
QMessageBox QLabel { color:#F1F5F9; }
)");
}

// ==============================================================================
// SECTION 16 : GESTION CENTRALISÉE DES ERREURS SQL
// ==============================================================================

void salle::signalerErreurSQL(const QString &contexte, const QSqlError &err,
                              QWidget *parent) const
{
    const QString texteErreur = err.isValid() ? err.text() : QString("Base de donnees non ouverte.");
    qDebug() << "[Erreur SQL]" << contexte << "->" << texteErreur;

    if (parent) {
        QMessageBox::warning(parent, "Erreur base de donnees",
                             QString("<b>%1</b><br>%2")
                                 .arg(contexte.toHtmlEscaped(), texteErreur.toHtmlEscaped()));
    }
}