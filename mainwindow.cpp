#include "mainwindow.h"
#include "apparence.h"
#include "connection.h"
#include "harmonisation.h"
#include "statistiques.h"

#include "gestion_evaluateurs.h"
#include "evaluateur.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {
struct InfoModule {
    QString cle;
    QString titre;
    QString sousTitre;
    QString icone;
    QString membre;
};

const QVector<InfoModule> &listeModules()
{
    static const QVector<InfoModule> m = {
        {"salles",       QStringLiteral("Salles & Smart Room"), QStringLiteral("Espaces, affectations, historique et capteurs en temps reel"), "salle",        "Rayen"},
        {"employes",     QStringLiteral("Employés"),            QStringLiteral("Comptes, rôles, statistiques et assistant intelligent"),         "employes",     "Lina"},
        {"participants", QStringLiteral("Participants"),        QStringLiteral("Inscriptions, CV, équipes et borne de saisie"),                  "participants", "Hamza"},
        {"evaluateurs",  QStringLiteral("Évaluateurs"),         QStringLiteral("Planning, métiers d'évaluation et badges RFID"),                 "evaluateurs",  "Chahd"},
        {"sponsors",     QStringLiteral("Sponsors"),            QStringLiteral("Partenariats, contrats scellés, portail QR et RFID"),            "sponsors",     "Fatma"},
        {"projets",      QStringLiteral("Projets"),             QStringLiteral("Suivi des projets, calendrier intelligent et assistant"),        "projets",      "Amine"},
    };
    return m;
}

InfoModule infoModule(const QString &cle)
{
    for (const auto &m : listeModules()) {
        if (m.cle == cle) return m;
    }
    return {};
}

QLabel *creerLabel(const QString &texte, const char *role, bool wrap = false)
{
    auto *l = new QLabel(texte);
    l->setProperty("hn", role);
    l->setWordWrap(wrap);
    return l;
}

static QWidget *enveloppeDefilante(QWidget *mod, int hauteurMin, QWidget *parent)
{
    auto *zone = new QScrollArea(parent);
    zone->setObjectName("defil_" + mod->objectName());
    zone->setWidgetResizable(true);
    zone->setFrameShape(QFrame::NoFrame);
    zone->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    mod->setMinimumHeight(hauteurMin);
    zone->setWidget(mod);
    return zone;
}

#ifdef MODULE_SALLES
class AdaptateurSalles : public QObject
{
public:
    AdaptateurSalles(QScrollArea *zone, QObject *parent) : QObject(parent), m_zone(zone) {}
    void appliquer()
    {
        QWidget *c = m_zone->widget();
        if (!c) return;
        auto *stats = c->findChild<QWidget *>("sallesPage_cardStats", Qt::FindDirectChildrenOnly);
        auto *nav = c->findChild<QWidget *>("sallesPage_frameNavbar", Qt::FindDirectChildrenOnly);
        auto *pied = c->findChild<QWidget *>("labelFooterSalles", Qt::FindDirectChildrenOnly);
        QWidget *bas = nullptr;
        for (QWidget *w : c->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (w->objectName().isEmpty() && w->y() >= 860 && w->width() > 1300 && qobject_cast<QFrame *>(w))
                bas = w;
        }
        if (bas) m_bas = bas;
        if (!stats) return;
        if (stats->property("hn_masque").toBool()) {
            const int largeur = qMax(981, m_zone->viewport()->width() - 30);
            const int hauteurTable = qMax(470, m_zone->viewport()->height() - 40);
            if (largeur == m_largeur && hauteurTable == m_hauteur) return;
            m_largeur = largeur; m_hauteur = hauteurTable;
            if (nav) nav->resize(largeur, nav->height());
            if (auto *carte = c->findChild<QWidget *>("cardTableSalles")) {
                carte->setGeometry(10, 385, largeur, hauteurTable);
                if (auto *table = carte->findChild<QWidget *>("tableSalles"))
                    table->setGeometry(15, 40, largeur - 30, hauteurTable - 55);
            }
            if (m_bas) m_bas->hide();
            if (pied) pied->move(14, 385 + hauteurTable + 12);
            c->setMinimumSize(largeur + 20, 385 + hauteurTable + 44);
            return;
        }
        const bool etroit = m_zone->viewport()->width() < 1425;
        if (etroit == m_etroit) return;
        m_etroit = etroit;
        if (etroit) {
            stats->setGeometry(10, 868, 981, 700);
            if (nav) nav->resize(981, nav->height());
            if (m_bas) m_bas->setGeometry(10, 1580, 981, 74);
            if (pied) pied->move(14, 1662);
            c->setMinimumSize(1000, 1700);
        } else {
            stats->setGeometry(1000, 155, 412, 700);
            if (nav) nav->resize(1402, nav->height());
            if (m_bas) m_bas->setGeometry(10, 868, 1402, 74);
            if (pied) pied->move(14, 950);
            c->setMinimumSize(1440, 1080);
        }
    }
protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::Resize || e->type() == QEvent::Show) appliquer();
        return false;
    }
private:
    QScrollArea *m_zone;
    QPointer<QWidget> m_bas;
    int m_etroit = -1;
    int m_largeur = -1, m_hauteur = -1;
};
#endif
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_cleActive(QStringLiteral("evaluateurs"))
{
    const InfoModule im = infoModule(m_cleActive);
    setWindowTitle(QStringLiteral("HACKNOVA — %1 (%2 · module-evaluators)").arg(im.titre, im.membre));
    setWindowIcon(QIcon(QStringLiteral(":/images/logo_sans_fond_petit.png")));
    setMinimumSize(1024, 640);

    auto *racine = new QWidget(this);
    racine->setProperty("hn", "racine");
    setCentralWidget(racine);

    auto *h = new QHBoxLayout(racine);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    m_sidebar = construireSidebar();
    h->addWidget(m_sidebar);

    auto *droite = new QWidget(racine);
    droite->setProperty("hn", "contenu");
    auto *v = new QVBoxLayout(droite);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    m_header = construireHeader();
    v->addWidget(m_header);

    m_pages = new QStackedWidget(droite);
    m_pages->setProperty("hn", "contenu");
    v->addWidget(m_pages, 1);
    h->addWidget(droite, 1);

    // Chargement du module actif uniquement
    QWidget *page = construireModuleActif();
    if (page) {
        if (Statistiques::moduleConcerne(m_cleActive))
            page = habiller(m_cleActive, page);
        m_pages->addWidget(page);
        m_pages->setCurrentWidget(page);
    }

    if (m_nav.contains(m_cleActive))
        m_nav[m_cleActive]->setChecked(true);

    majEtatBase();
    majIcones();
    connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, &MainWindow::majIcones);
    QTimer::singleShot(100, this, [this]() { deplacerIndicateur(false); });
}

MainWindow::~MainWindow()
{
#ifdef MODULE_PARTICIPANTS
    delete m_hoteParticipants;
    m_hoteParticipants = nullptr;
    m_participants = nullptr;
    delete m_uiParticipants;
    m_uiParticipants = nullptr;
#endif
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    deplacerIndicateur(false);
}

QFrame *MainWindow::construireSidebar()
{
    auto *f = new QFrame;
    f->setProperty("hn", "sidebar");
    f->setFixedWidth(252);
    auto *v = new QVBoxLayout(f);
    v->setContentsMargins(14, 18, 14, 16);
    v->setSpacing(3);

    auto *marque = new QHBoxLayout;
    marque->setSpacing(10);
    auto *logo = new QLabel;
    logo->setPixmap(QPixmap(QStringLiteral(":/images/logo_sans_fond_petit.png"))
                        .scaled(40, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto *col = new QVBoxLayout;
    col->setSpacing(0);
    m_lblMarque = creerLabel(QStringLiteral("HACKNOVA"), "marque");
    m_lblSousMarque = creerLabel(QStringLiteral("SMART HACKATHON"), "sousmarque");
    col->addWidget(m_lblMarque);
    col->addWidget(m_lblSousMarque);
    marque->addWidget(logo);
    marque->addLayout(col, 1);
    v->addLayout(marque);
    v->addSpacing(14);

    m_lblSection = creerLabel(QStringLiteral("MODULES"), "section");
    v->addWidget(m_lblSection);

    m_groupeNav = new QButtonGroup(this);
    m_groupeNav->setExclusive(true);

    for (const InfoModule &m : listeModules()) {
        const QString texte = QStringLiteral("   ") + QString(m.titre).replace("&", "&&");
        auto *b = new QPushButton(texte);
        b->setProperty("hn", "nav");
        b->setProperty("hn_texte", texte);
        b->setObjectName("nav_" + m.cle);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setIconSize(QSize(20, 20));
        if (m.cle == m_cleActive) {
            b->setToolTip(m.titre + QStringLiteral(" — module actif (") + m.membre + QStringLiteral(")"));
        } else {
            b->setToolTip(m.titre + QStringLiteral(" — indisponible pour le moment..."));
            auto *cadenas = new QLabel(b);
            cadenas->setObjectName("verrouNav");
            cadenas->setAttribute(Qt::WA_TransparentForMouseEvents);
            cadenas->setStyleSheet("background:transparent;");
            auto *l = new QHBoxLayout(b);
            l->setContentsMargins(0, 0, 14, 0);
            l->addStretch();
            l->addWidget(cadenas);
        }
        m_groupeNav->addButton(b);
        const QString cle = m.cle;
        connect(b, &QPushButton::clicked, this, [this, cle]() { onBoutonMenu(cle); });
        v->addWidget(b);
        m_nav[m.cle] = b;
    }

    v->addStretch();

    m_indicateur = new QFrame(f);
    m_indicateur->setProperty("hn", "indicateur");
    m_indicateur->hide();
    m_animIndicateur = new QPropertyAnimation(m_indicateur, "geometry", this);
    m_animIndicateur->setDuration(240);
    m_animIndicateur->setEasingCurve(QEasingCurve::OutCubic);

    const InfoModule actif = infoModule(m_cleActive);
    m_lblPiedSidebar = creerLabel(
        QStringLiteral("Module actif : <b>%1</b><br>Responsable : %2")
            .arg(actif.titre.toHtmlEscaped(), actif.membre.toHtmlEscaped()),
        "faible", true);
    v->addWidget(m_lblPiedSidebar);
    v->addSpacing(6);

    m_btnReduire = new QPushButton(QStringLiteral("   Réduire le menu"));
    m_btnReduire->setProperty("hn", "nav");
    m_btnReduire->setProperty("hn_texte", QStringLiteral("   Réduire le menu"));
    m_btnReduire->setCursor(Qt::PointingHandCursor);
    m_btnReduire->setIconSize(QSize(20, 20));
    connect(m_btnReduire, &QPushButton::clicked, this, &MainWindow::basculerSidebar);
    v->addWidget(m_btnReduire);

    return f;
}

QFrame *MainWindow::construireHeader()
{
    const InfoModule im = infoModule(m_cleActive);
    auto *f = new QFrame;
    f->setProperty("hn", "header");
    f->setFixedHeight(84);
    auto *h = new QHBoxLayout(f);
    h->setContentsMargins(28, 8, 22, 8);
    h->setSpacing(12);

    auto *col = new QVBoxLayout;
    col->setSpacing(1);
    m_lblFil = creerLabel(QStringLiteral("HACKNOVA  ›  MODULE AUTONOME  ›  ") + im.titre.toUpper(), "fil");
    m_lblTitre = creerLabel(im.titre + QStringLiteral("  ·  ") + im.membre, "titre");
    m_lblTitre->setStyleSheet("font-size:20px;");
    m_lblSousTitre = creerLabel(im.sousTitre, "faible");
    col->addWidget(m_lblFil);
    col->addWidget(m_lblTitre);
    col->addWidget(m_lblSousTitre);
    h->addLayout(col);
    h->addStretch();

    m_lblEtatBase = new QLabel;
    m_lblEtatBase->setProperty("hn", "horloge");
    m_lblEtatBase->setFixedHeight(32);
    h->addWidget(m_lblEtatBase);

    m_btnTheme = new QPushButton;
    m_btnTheme->setProperty("hn", "icone");
    m_btnTheme->setToolTip(QStringLiteral("Basculer Mode Sombre / Mode Clair"));
    m_btnTheme->setCursor(Qt::PointingHandCursor);
    m_btnTheme->setIconSize(QSize(20, 20));
    m_btnTheme->setFixedSize(40, 40);
    connect(m_btnTheme, &QPushButton::clicked, this, &MainWindow::basculerTheme);
    h->addWidget(m_btnTheme);

    return f;
}

void MainWindow::onBoutonMenu(const QString &cle)
{
    if (cle == m_cleActive) {
        if (m_nav.contains(m_cleActive))
            m_nav[m_cleActive]->setChecked(true);
        deplacerIndicateur(true);
        return;
    }

    if (m_nav.contains(m_cleActive))
        m_nav[m_cleActive]->setChecked(true);
    deplacerIndicateur(false);

    const InfoModule im = infoModule(cle);
    QMessageBox::information(
        this,
        QStringLiteral("Module indisponible"),
        QStringLiteral("Le module « %1 » est indisponible pour le moment...").arg(im.titre));
}

QWidget *MainWindow::habiller(const QString &cle, QWidget *page)
{
    if (!page) return page;
    Statistiques::masquerAnciennes(cle, page);
    auto *hote = new QWidget(m_pages);
    hote->setObjectName("hote_" + cle);
    auto *v = new QVBoxLayout(hote);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto *bande = new Statistiques::Bande(cle, infoModule(cle).titre, hote);
    v->addWidget(bande);
    v->addWidget(page, 1);
    return hote;
}

void MainWindow::masquerWidgets(QWidget *racine, const QStringList &noms)
{
    if (!racine) return;
    for (const QString &n : noms) {
        if (QWidget *w = racine->findChild<QWidget *>(n))
            w->hide();
    }
}

void MainWindow::cliquer(QWidget *racine, const QString &nomBouton)
{
    if (!racine) return;
    if (auto *b = racine->findChild<QAbstractButton *>(nomBouton))
        b->click();
}

QWidget *MainWindow::construireModuleActif()
{
#ifdef MODULE_SALLES
    m_salle = new salle(m_pages);
    m_salle->setWindowFlags(Qt::Widget);
    masquerWidgets(m_salle, {"sallesPage_labelNavLogo", "sallesPage_labelNavBrand", "sallesPage_labelNavSub",
                             "sallesPage_btnSalles", "sallesPage_btnNotifications", "sallesPage_btnProfil",
                             "sallesPage_btnDeconnexion"});
    Harmonisation::enregistrerRacine(m_salle);
    if (auto *zone = m_salle->findChild<QScrollArea *>("scrollSalles")) {
        auto *a = new AdaptateurSalles(zone, zone);
        zone->viewport()->installEventFilter(a);
    }
    cliquer(m_salle, "sallesPage_btnSalles");
    return m_salle;
#endif

#ifdef MODULE_EMPLOYES
    m_employes = new integration(m_pages);
    m_employes->setWindowFlags(Qt::Widget);
    masquerWidgets(m_employes, {"frameNavbar", "labelNavLogo", "labelNavBrand", "labelNavSub", "btnDashboard",
                                "btnEmployes", "btnSalles", "btnEvaluateurs", "btnParticipants", "btnSponsors",
                                "btnProjets", "btnNotifications", "btnProfil", "btnDeconnexion"});
    m_employes->adapterMiseEnPage();
    m_employes->setMinimumSize(0, 0);
    Harmonisation::enregistrerRacine(m_employes);
    m_employes->ouvrirSessionIntegration(QStringLiteral("admin"), QStringLiteral("Administrateur"));
    return m_employes;
#endif

#ifdef MODULE_PARTICIPANTS
    m_hoteParticipants = new QWidget(m_pages);
    m_uiParticipants = new Ui::participants;
    m_uiParticipants->setupUi(m_hoteParticipants);
    m_uiParticipants->pageParticipants->setStyleSheet(R"(
      QWidget#pageParticipants { background-color: #0C121C; }
      QWidget { color: #E2E8F0; font-family: 'Segoe UI'; font-size: 13px; }
      QFrame { border-color: #334155; }
      QLineEdit, QComboBox, QSpinBox, QTextEdit {
        background-color: #1E2939; color: #F1F5F9;
        border: 1px solid #334155; border-radius: 7px; padding: 5px;
      }
      QTableWidget { background-color: #121826; alternate-background-color: #182231;
        color: #E2E8F0; gridline-color: #334155; border: 1px solid #334155; }
      QPushButton { background-color: #1E2939; color: #F8FAFC;
        border: 1px solid #334155; border-radius: 7px; padding: 7px; font-weight: 600; }
      QPushButton:hover { background-color: #4F46E5; }
      QHeaderView::section { background-color: #1E1B4B; color: #F1F5F9; padding: 8px; border: 0px; border-right: 1px solid #334155; }
      QTableWidget { selection-background-color: #4338CA; selection-color: #FFFFFF; }
      QFrame#frameNavbarParticipants, QFrame#cardFormParticipants, QFrame#cardTableParticipants, QFrame#frameAnalyst, QFrame#frameSaisieCV { background-color: #121826; border-color: #334155; }
      QLabel#labelFormTitlePart, QLabel#labelTableTitlePart, QLabel#lblTitreCV { color: #818CF8; }
      QLabel#labelNavBrandPart, QLabel#labelTitlePart { color: #FFFFFF; }
      QPushButton#btnAjouterPart, QPushButton#btnModifierPart, QPushButton#btnExporterPart, QPushButton#btnAnalyserCV { background-color: #4338CA; color: #FFFFFF; border-color: #3730A3; }
      QPushButton#btnRechercherPart { background-color: #059669; color: #FFFFFF; border-color: #047857; }
      QPushButton#btnDeconnexionPart, QPushButton#btnSupprimerPart { background-color: #DC2626; color: #FFFFFF; border-color: #B91C1C; }
      QPushButton#btnParcourirCV, QPushButton#btnTrierPart, QPushButton#btnANNULER { background-color: #1E2939; color: #FFFFFF; border-color: #334155; }
)");
    m_participants = new ParticipantModule(m_uiParticipants, m_hoteParticipants);
    m_uiParticipants->frameNavbarParticipants->hide();
    m_uiParticipants->stackedWidget->setCurrentWidget(m_uiParticipants->pageParticipants);
    Harmonisation::enregistrerRacine(m_hoteParticipants);
    return m_hoteParticipants;
#endif

#ifdef MODULE_EVALUATEURS
    if (Connection::createInstance().isConnected()) {
        QString err;
        Evaluateur::reinitialiserPresencesAuDemarrage(&err);
    }
    m_evaluateurs = new GestionEvaluateurs(m_pages);
    m_evaluateurs->setWindowFlags(Qt::Widget);
    Harmonisation::enregistrerRacine(m_evaluateurs);
    masquerWidgets(m_evaluateurs, {"frameNavbar"});
    return enveloppeDefilante(m_evaluateurs, 1040, m_pages);
#endif

#ifdef MODULE_SPONSORS
    m_sponsors = new Sponsoring(m_pages);
    m_sponsors->setWindowFlags(Qt::Widget);
    Harmonisation::enregistrerRacine(m_sponsors);
    return enveloppeDefilante(m_sponsors, 900, m_pages);
#endif

#ifdef MODULE_PROJETS
    m_projets = new ProjetWidget(m_pages);
    Harmonisation::enregistrerRacine(m_projets);
    if (!m_projets->initialiserBase()) {
        QMessageBox::warning(this, QStringLiteral("Base de données"),
                             QStringLiteral("Initialisation de la base du module Projets impossible."));
    }
    return enveloppeDefilante(m_projets, 1000, m_pages);
#endif
}

void MainWindow::deplacerIndicateur(bool anime)
{
    QAbstractButton *b = m_groupeNav ? m_groupeNav->checkedButton() : nullptr;
    if (!b || !b->isVisible()) {
        m_indicateur->hide();
        return;
    }
    const QPoint p = b->mapTo(m_sidebar, QPoint(0, 0));
    const QRect cible(4, p.y() + 9, 4, qMax(8, b->height() - 18));
    m_animIndicateur->stop();
    if (!anime || !m_indicateur->isVisible()) {
        m_indicateur->setGeometry(cible);
    } else {
        m_animIndicateur->setStartValue(m_indicateur->geometry());
        m_animIndicateur->setEndValue(cible);
        m_animIndicateur->start();
    }
    m_indicateur->show();
    m_indicateur->raise();
}

void MainWindow::majEtatBase()
{
    Connection &cx = Connection::createInstance();
    const auto &p = Apparence::palette();
    if (!cx.isConnected()) {
        m_lblEtatBase->setText(QStringLiteral("●  Base indisponible"));
        m_lblEtatBase->setStyleSheet(QStringLiteral("color:%1;font-weight:700;padding:0 12px;").arg(p.danger.name()));
    } else if (cx.modeDemo()) {
        m_lblEtatBase->setText(QStringLiteral("●  Mode local SQLite"));
        m_lblEtatBase->setStyleSheet(QStringLiteral("color:%1;font-weight:700;padding:0 12px;").arg(p.alerte.name()));
    } else {
        m_lblEtatBase->setText(QStringLiteral("●  Oracle connectée (%1)").arg(cx.dsn()));
        m_lblEtatBase->setStyleSheet(QStringLiteral("color:%1;font-weight:700;padding:0 12px;").arg(p.succes.name()));
    }
}

void MainWindow::majIcones()
{
    const auto &p = Apparence::palette();
    for (const InfoModule &m : listeModules()) {
        if (!m_nav.contains(m.cle)) continue;
        QPushButton *b = m_nav[m.cle];
        b->setIcon(Apparence::icone(m.icone, m.cle == m_cleActive ? p.accent : p.texteDoux, 20));
        if (auto *cadenas = b->findChild<QLabel *>("verrouNav")) {
            cadenas->setPixmap(Apparence::icone("verrou", p.texteFaible, 14).pixmap(14, 14));
            cadenas->setVisible(!m_menuCompact);
        }
    }
    m_btnReduire->setIcon(Apparence::icone(m_menuCompact ? "chevronD" : "chevronG", p.texteDoux, 20));
    m_btnTheme->setIcon(Apparence::icone(Apparence::estSombre() ? "soleil" : "lune", p.texteDoux, 20));
    majEtatBase();
}

void MainWindow::basculerTheme()
{
    Apparence::definirMode(Apparence::estSombre() ? Apparence::Mode::Clair : Apparence::Mode::Sombre);
}

void MainWindow::basculerSidebar()
{
    m_menuCompact = !m_menuCompact;
    m_sidebar->setFixedWidth(m_menuCompact ? 76 : 252);
    m_lblMarque->setVisible(!m_menuCompact);
    m_lblSousMarque->setVisible(!m_menuCompact);
    m_lblSection->setVisible(!m_menuCompact);
    m_lblPiedSidebar->setVisible(!m_menuCompact);

    for (auto it = m_nav.begin(); it != m_nav.end(); ++it) {
        it.value()->setText(m_menuCompact ? QString() : it.value()->property("hn_texte").toString());
        if (auto *cadenas = it.value()->findChild<QLabel *>("verrouNav"))
            cadenas->setVisible(!m_menuCompact);
    }
    m_btnReduire->setText(m_menuCompact ? QString() : m_btnReduire->property("hn_texte").toString());
    majIcones();
    QTimer::singleShot(20, this, [this]() { deplacerIndicateur(false); });
}