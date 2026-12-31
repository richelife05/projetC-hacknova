#include "mainwindow.h"
#include "apparence.h"
#include "connection.h"
#include "employe.h"
#include "harmonisation.h"
#include "recuperation.h"
#include "son.h"
#include "statistiques.h"

#include <QAbstractButton>
#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QResizeEvent>
#include <QSettings>
#include <QSqlQuery>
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

class PanneauMarque : public QWidget
{
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0, 0, width(), height());
        g.setColorAt(0, Apparence::teinte(QColor("#1E1B4B")));
        g.setColorAt(0.55, Apparence::teinte(QColor("#312E81")));
        g.setColorAt(1, Apparence::teinte(QColor("#4338CA")));
        p.fillRect(rect(), g);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 14));
        p.drawEllipse(QPointF(width() * 0.85, height() * 0.12), 190, 190);
        p.setBrush(QColor(255, 255, 255, 10));
        p.drawEllipse(QPointF(width() * 0.1, height() * 0.95), 240, 240);
        p.setBrush(Apparence::teinte(QColor(129, 140, 248, 40)));
        p.drawEllipse(QPointF(width() * 0.75, height() * 0.8), 90, 90);
        p.setBrush(QColor(255, 255, 255, 22));
        for (int x = 40; x < width(); x += 34)
            for (int y = 40; y < 200; y += 34)
                p.drawEllipse(QPointF(x, y), 1.4, 1.4);
    }
};

QLabel *creerLabel(const QString &texte, const char *role, bool wrap = false)
{
    auto *l = new QLabel(texte);
    l->setProperty("hn", role);
    l->setWordWrap(wrap);
    return l;
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_cleActive(QStringLiteral("employes"))
{
    const InfoModule im = infoModule(m_cleActive);
    setWindowTitle(QStringLiteral("HACKNOVA — %1 (%2 · module-employees)").arg(im.titre, im.membre));
    setWindowIcon(QIcon(QStringLiteral(":/images/logo_sans_fond_petit.png")));
    setMinimumSize(1024, 640);

    m_racine = new QStackedWidget(this);
    m_racine->setProperty("hn", "racine");
    setCentralWidget(m_racine);

    m_pageLogin = construireLogin();
    m_pageCoque = construireCoque();
    m_racine->addWidget(m_pageLogin);
    m_racine->addWidget(m_pageCoque);
    m_racine->setCurrentWidget(m_pageLogin);

    // Module Employes (Lina) : cree des le depart car il porte la logique de connexion
    m_employes = new integration(m_pages);
    m_employes->setWindowFlags(Qt::Widget);
    masquerWidgets(m_employes, {"frameNavbar", "labelNavLogo", "labelNavBrand", "labelNavSub", "btnDashboard",
                                "btnEmployes", "btnSalles", "btnEvaluateurs", "btnParticipants", "btnSponsors",
                                "btnProjets", "btnNotifications", "btnProfil", "btnDeconnexion"});
    m_employes->adapterMiseEnPage();
    m_employes->setMinimumSize(0, 0);
    Harmonisation::enregistrerRacine(m_employes);

    QWidget *page = Statistiques::moduleConcerne(m_cleActive) ? habiller(m_cleActive, m_employes) : m_employes;
    m_pages->addWidget(page);
    m_pages->setCurrentWidget(page);

    if (m_nav.contains(m_cleActive))
        m_nav[m_cleActive]->setChecked(true);

    majEtatBase();
    majIcones();
    connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, &MainWindow::majIcones);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    deplacerIndicateur(false);
}

// ---------------------------------------------------------------------------
// Page de connexion (meme design & logique que HACKNOVA)
// ---------------------------------------------------------------------------
QWidget *MainWindow::construireLogin()
{
    auto *page = new QWidget;
    page->setProperty("hn", "racine");
    auto *h = new QHBoxLayout(page);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    // Panneau de marque gauche
    auto *marque = new PanneauMarque;
    marque->setProperty("hn_fixe", true);
    marque->setMinimumWidth(520);
    auto *mv = new QVBoxLayout(marque);
    mv->setContentsMargins(64, 56, 64, 48);
    mv->setSpacing(14);
    auto *logo = new QLabel;
    logo->setPixmap(QPixmap(QStringLiteral(":/images/logo_sans_fond_petit.png"))
                        .scaled(92, 92, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto *titre = new QLabel(QStringLiteral("HACKNOVA"));
    titre->setStyleSheet("color:#FFFFFF;font-size:44px;font-weight:900;letter-spacing:6px;background:transparent;");
    auto *slogan = new QLabel(QStringLiteral("Smart Hackathon Management System"));
    slogan->setStyleSheet("color:#C7D2FE;font-size:16px;font-weight:600;letter-spacing:1px;background:transparent;");
    mv->addWidget(logo);
    mv->addSpacing(8);
    mv->addWidget(titre);
    mv->addWidget(slogan);
    mv->addSpacing(28);

    const QList<QStringList> atouts = {
        {"employes",  QStringLiteral("Gestion des employés"), QStringLiteral("Comptes, rôles, statuts et affectation aux salles")},
        {"dashboard", QStringLiteral("Statistiques"),         QStringLiteral("Vue d'ensemble et indicateurs en temps réel")},
        {"bouclier",  QStringLiteral("Accès sécurisé"),       QStringLiteral("Authentification, récupération par code et conditions")},
        {"salle",     QStringLiteral("Connexion base"),       QStringLiteral("Synchronisé avec Oracle (bascule locale SQLite si absent)")}
    };
    for (const QStringList &a : atouts) {
        auto *row = new QHBoxLayout;
        row->setSpacing(14);
        auto *ic = new QLabel;
        ic->setFixedSize(40, 40);
        ic->setAlignment(Qt::AlignCenter);
        ic->setStyleSheet("background:rgba(255,255,255,0.10);border-radius:12px;");
        ic->setPixmap(Apparence::icone(a[0], QColor("#E0E7FF"), 22).pixmap(22, 22));
        auto *col = new QVBoxLayout;
        col->setSpacing(1);
        auto *t = new QLabel(a[1]);
        t->setStyleSheet("color:#FFFFFF;font-size:14px;font-weight:700;background:transparent;");
        auto *d = new QLabel(a[2]);
        d->setStyleSheet("color:#A5B4FC;font-size:12px;background:transparent;");
        col->addWidget(t);
        col->addWidget(d);
        row->addWidget(ic);
        row->addLayout(col, 1);
        mv->addLayout(row);
    }
    mv->addStretch();
    auto *equipe = new QLabel(QStringLiteral("HACKNOVA · Module Employés (Lina) — Version ")
                              + QCoreApplication::applicationVersion());
    equipe->setStyleSheet("color:#A5B4FC;font-size:11px;background:transparent;");
    mv->addWidget(equipe);
    h->addWidget(marque, 5);

    // Formulaire droit
    auto *droite = new QWidget;
    droite->setProperty("hn", "racine");
    auto *dv = new QVBoxLayout(droite);
    dv->setContentsMargins(40, 24, 40, 24);
    auto *barre = new QHBoxLayout;
    barre->addStretch();
    auto *btnThemeLogin = new QPushButton;
    btnThemeLogin->setProperty("hn", "icone");
    btnThemeLogin->setObjectName("btnThemeLogin");
    btnThemeLogin->setToolTip(QStringLiteral("Basculer Mode Sombre / Mode Clair"));
    btnThemeLogin->setCursor(Qt::PointingHandCursor);
    btnThemeLogin->setIconSize(QSize(20, 20));
    btnThemeLogin->setFixedSize(40, 40);
    connect(btnThemeLogin, &QPushButton::clicked, this, &MainWindow::basculerTheme);
    barre->addWidget(btnThemeLogin);
    dv->addLayout(barre);
    dv->addStretch();

    auto *carte = new QFrame;
    carte->setProperty("hn", "carte");
    carte->setFixedWidth(440);
    auto *cv = new QVBoxLayout(carte);
    cv->setContentsMargins(36, 36, 36, 32);
    cv->setSpacing(10);
    cv->addWidget(creerLabel(QStringLiteral("Connexion"), "titre"));
    cv->addWidget(creerLabel(QStringLiteral("Accédez à votre espace HACKNOVA — Module Employés."), "soustitre", true));
    cv->addSpacing(12);
    cv->addWidget(creerLabel(QStringLiteral("IDENTIFIANT"), "faible"));
    m_editId = new QLineEdit;
    m_editId->setProperty("hn", "champ");
    m_editId->setPlaceholderText(QStringLiteral("ex. EMP-001 ou admin"));
    m_editId->setText(QSettings().value("confidentialite/memoriser_id", true).toBool()
                          ? QSettings().value("session/identifiant").toString()
                          : QString());
    cv->addWidget(m_editId);
    cv->addSpacing(4);
    cv->addWidget(creerLabel(QStringLiteral("MOT DE PASSE"), "faible"));
    m_editMdp = new QLineEdit;
    m_editMdp->setProperty("hn", "champ");
    m_editMdp->setEchoMode(QLineEdit::Password);
    m_editMdp->setPlaceholderText(QStringLiteral("••••••••"));
    auto *oeil = m_editMdp->addAction(Apparence::icone("oeil", Apparence::palette().texteFaible, 18),
                                      QLineEdit::TrailingPosition);
    oeil->setObjectName("actionOeil");
    oeil->setToolTip(QStringLiteral("Afficher / masquer le mot de passe"));
    connect(oeil, &QAction::triggered, this, [this]() {
        m_editMdp->setEchoMode(m_editMdp->echoMode() == QLineEdit::Password ? QLineEdit::Normal : QLineEdit::Password);
    });
    cv->addWidget(m_editMdp);

    auto *ligne = new QHBoxLayout;
    m_caseSouvenir = new QCheckBox(QStringLiteral("Se souvenir de moi"));
    m_caseSouvenir->setProperty("hn", "case");
    m_caseSouvenir->setChecked(QSettings().value("confidentialite/memoriser_id", true).toBool());
    auto *oubli = new QPushButton(QStringLiteral("Mot de passe oublié ?"));
    oubli->setProperty("hn", "lien");
    oubli->setCursor(Qt::PointingHandCursor);
    connect(oubli, &QPushButton::clicked, this, &MainWindow::motDePasseOublie);
    ligne->addWidget(m_caseSouvenir);
    ligne->addStretch();
    ligne->addWidget(oubli);
    cv->addLayout(ligne);
    cv->addSpacing(4);

    // Conditions d'utilisation obligatoires
    auto *cond = new QHBoxLayout;
    cond->setSpacing(6);
    m_caseConditions = new QCheckBox;
    m_caseConditions->setProperty("hn", "case");
    auto *texteCond = new QLabel(
        QStringLiteral("J'accepte les <a href='#' style='color:%1;font-weight:700;text-decoration:none'>"
                       "conditions d'utilisation</a> de HACKNOVA")
            .arg(Apparence::palette().accent.name()));
    texteCond->setObjectName("lblConditions");
    texteCond->setProperty("hn", "texte");
    texteCond->setWordWrap(true);
    connect(texteCond, &QLabel::linkActivated, this, [this]() {
        if (Conditions::afficher(this, true))
            m_caseConditions->setChecked(true);
    });
    cond->addWidget(m_caseConditions, 0, Qt::AlignTop);
    cond->addWidget(texteCond, 1);
    cv->addLayout(cond);
    cv->addSpacing(8);

    m_btnConnexion = new QPushButton(QStringLiteral("Se connecter"));
    m_btnConnexion->setProperty("hn", "primaire");
    m_btnConnexion->setCursor(Qt::PointingHandCursor);
    m_btnConnexion->setMinimumHeight(46);
    cv->addWidget(m_btnConnexion);

    auto majBouton = [this]() {
        m_btnConnexion->setEnabled(!m_editId->text().trimmed().isEmpty()
                                   && !m_editMdp->text().isEmpty()
                                   && m_caseConditions->isChecked());
    };
    connect(m_editId, &QLineEdit::textChanged, this, majBouton);
    connect(m_editMdp, &QLineEdit::textChanged, this, majBouton);
    connect(m_caseConditions, &QCheckBox::toggled, this, majBouton);
    majBouton();
    connect(m_btnConnexion, &QPushButton::clicked, this, &MainWindow::tenterConnexion);
    connect(m_editMdp, &QLineEdit::returnPressed, this, [this]() {
        if (m_btnConnexion->isEnabled()) tenterConnexion();
    });
    connect(m_editId, &QLineEdit::returnPressed, m_editMdp, qOverload<>(&QWidget::setFocus));

    cv->addSpacing(6);
    m_lblEtatBaseLogin = creerLabel(QString(), "faible");
    m_lblEtatBaseLogin->setAlignment(Qt::AlignCenter);
    cv->addWidget(m_lblEtatBaseLogin);

    auto *centre = new QHBoxLayout;
    centre->addStretch();
    centre->addWidget(carte);
    centre->addStretch();
    dv->addLayout(centre);
    dv->addStretch();
    auto *pied = creerLabel(QStringLiteral("© 2026 HACKNOVA · Qt ") + QString(qVersion()) + QStringLiteral(" · Oracle"), "faible");
    pied->setAlignment(Qt::AlignCenter);
    dv->addWidget(pied);
    h->addWidget(droite, 6);
    return page;
}

// ---------------------------------------------------------------------------
// Authentification
// ---------------------------------------------------------------------------
void MainWindow::tenterConnexion()
{
    const QString id = m_editId->text().trimmed();
    const QString mdp = m_editMdp->text();
    if (id.isEmpty() || mdp.isEmpty() || !m_caseConditions->isChecked())
        return;

    Connection &cx = Connection::createInstance();
    if (!cx.verifier()) {
        majEtatBase();
        QMessageBox::critical(this, QStringLiteral("Base de données"),
                              QStringLiteral("Connexion à Oracle impossible. Vérifiez la source ODBC « HACKNOVA ».\n\n")
                                  + cx.lastError());
        return;
    }
    majEtatBase();

    const bool ok = Employe::existe(id) ? connexionEmploye(id, mdp) : connexionUtilisateur(id, mdp);
    if (!ok) {
        m_editMdp->selectAll();
        m_editMdp->setFocus();
        return;
    }

    Conditions::enregistrerAcceptation(m_session.id);
    QSettings s;
    s.setValue("confidentialite/memoriser_id", m_caseSouvenir->isChecked());
    if (m_caseSouvenir->isChecked())
        s.setValue("session/identifiant", id);
    else
        s.remove("session/identifiant");

    m_editMdp->clear();
    ouvrirSession(m_session);
}

bool MainWindow::connexionEmploye(const QString &id, const QString &mdp)
{
    auto *lid = m_employes->findChild<QLineEdit *>("lineEditIdentifiant");
    auto *lmdp = m_employes->findChild<QLineEdit *>("lineEditMotDePasse");
    auto *pile = m_employes->findChild<QStackedWidget *>("stackedWidget");
    if (!lid || !lmdp || !pile) return false;

    lid->setText(id);
    lmdp->setText(mdp);
    cliquer(m_employes, "pushButtonConnexion");
    lmdp->clear();
    if (pile->currentIndex() != 1)
        return false;

    masquerWidgets(m_employes, {"btnSalles", "btnDashboard", "btnEvaluateurs", "btnParticipants", "btnSponsors",
                                "btnProjets", "btnNotifications", "btnProfil", "btnEmployes", "btnDeconnexion"});
    Employe e;
    Employe::trouver(id, e);
    Session s;
    s.id = e.getId().isEmpty() ? id : e.getId();
    s.nom = e.getNom();
    s.prenom = e.getPrenom();
    s.role = e.getRole();
    s.statut = e.getStatut();
    s.source = QStringLiteral("EMPLOYE");
    m_session = s;
    return true;
}

bool MainWindow::connexionUtilisateur(const QString &id, const QString &mdp)
{
    QSqlQuery q(Connection::createInstance().database());
    q.prepare(QStringLiteral("SELECT IDENTIFIANT, STATUT FROM UTILISATEURS WHERE UPPER(IDENTIFIANT) = UPPER(?) AND MOT_DE_PASSE = ?"));
    q.addBindValue(id);
    q.addBindValue(mdp);
    if (!q.exec() || !q.next()) {
        QMessageBox::warning(this, QStringLiteral("Connexion refusée"),
                             QStringLiteral("Identifiant ou mot de passe incorrect."));
        return false;
    }
    if (q.value(1).toString().compare(QStringLiteral("Actif"), Qt::CaseInsensitive) != 0) {
        QMessageBox::warning(this, QStringLiteral("Connexion refusée"),
                             QStringLiteral("Ce compte est inactif."));
        return false;
    }

    Session s;
    s.id = q.value(0).toString();
    s.nom = s.id;
    s.role = QStringLiteral("Administrateur");
    s.statut = QStringLiteral("Actif");
    s.source = QStringLiteral("UTILISATEURS");
    if (id.compare("admin", Qt::CaseInsensitive) == 0 || id.compare("rayen", Qt::CaseInsensitive) == 0) {
        s.prenom = QStringLiteral("Rayen");
        s.nom = QStringLiteral("Ouerghemmi");
    }
    m_session = s;
    m_employes->ouvrirSessionIntegration(id, QStringLiteral("Administrateur"));
    return true;
}

void MainWindow::ouvrirSession(const Session &s)
{
    m_session = s;
    m_session.debut = QDateTime::currentDateTime();
    Son::jouer(Son::Bienvenue);
    m_lblPiedSidebar->setText(
        QStringLiteral("Connecté : <b>%1</b><br>%2 · %3")
            .arg(m_session.nomComplet().toHtmlEscaped(),
                 m_session.role.toHtmlEscaped(),
                 m_session.id.toHtmlEscaped()));
    m_racine->setCurrentWidget(m_pageCoque);
    animerPage(m_pageCoque);
    QTimer::singleShot(80, this, [this]() { deplacerIndicateur(false); });
}

void MainWindow::deconnecter()
{
    if (!m_session.valide()) return;
    if (m_session.source == "EMPLOYE") {
        cliquer(m_employes, "btnDeconnexion");
        auto *pile = m_employes->findChild<QStackedWidget *>("stackedWidget");
        if (pile && pile->currentIndex() != 0)
            return;
    } else if (QMessageBox::question(this, QStringLiteral("Déconnexion"),
                                     QStringLiteral("Voulez-vous vraiment vous déconnecter ?"),
                                     QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    if (m_session.source != "EMPLOYE")
        m_employes->fermerSessionIntegration();
    m_session = Session();
    m_racine->setCurrentWidget(m_pageLogin);
    animerPage(m_pageLogin);
    m_editMdp->clear();
    m_editMdp->setFocus();
}

void MainWindow::motDePasseOublie()
{
    AssistantRecuperation a(this, m_editId->text().trimmed());
    if (a.exec() == QDialog::Accepted && !a.identifiantReinitialise().isEmpty()) {
        m_editId->setText(a.identifiantReinitialise());
        m_editMdp->clear();
        m_editMdp->setFocus();
        QMessageBox::information(this, QStringLiteral("Mot de passe modifié"),
                                 QStringLiteral("Votre mot de passe a été mis à jour. Connectez-vous avec votre nouveau mot de passe."));
    }
}

void MainWindow::animerPage(QWidget *page)
{
    if (!page) return;
    auto *effet = new QGraphicsOpacityEffect(page);
    page->setGraphicsEffect(effet);
    auto *anim = new QPropertyAnimation(effet, "opacity", page);
    anim->setDuration(220);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(anim, &QPropertyAnimation::finished, page, [page]() { page->setGraphicsEffect(nullptr); });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// ---------------------------------------------------------------------------
// Coque principale : barre laterale + en-tete + module Employes
// ---------------------------------------------------------------------------
QWidget *MainWindow::construireCoque()
{
    auto *page = new QWidget;
    page->setProperty("hn", "racine");
    auto *h = new QHBoxLayout(page);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    m_sidebar = construireSidebar();
    h->addWidget(m_sidebar);

    auto *droite = new QWidget(page);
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
    return page;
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

    m_lblPiedSidebar = creerLabel(QStringLiteral("Module actif : <b>Employés</b><br>Responsable : Lina"), "faible", true);
    v->addWidget(m_lblPiedSidebar);
    v->addSpacing(6);

    m_btnReduire = new QPushButton(QStringLiteral("   Réduire le menu"));
    m_btnReduire->setProperty("hn", "nav");
    m_btnReduire->setProperty("hn_texte", QStringLiteral("   Réduire le menu"));
    m_btnReduire->setCursor(Qt::PointingHandCursor);
    m_btnReduire->setIconSize(QSize(20, 20));
    connect(m_btnReduire, &QPushButton::clicked, this, &MainWindow::basculerSidebar);
    v->addWidget(m_btnReduire);

    m_btnDeconnexion = new QPushButton(QStringLiteral("   Déconnexion"));
    m_btnDeconnexion->setProperty("hn", "nav");
    m_btnDeconnexion->setProperty("hn_texte", QStringLiteral("   Déconnexion"));
    m_btnDeconnexion->setCursor(Qt::PointingHandCursor);
    m_btnDeconnexion->setIconSize(QSize(20, 20));
    connect(m_btnDeconnexion, &QPushButton::clicked, this, &MainWindow::deconnecter);
    v->addWidget(m_btnDeconnexion);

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
    QString texte, couleur;
    if (!cx.isConnected()) {
        texte = QStringLiteral("●  Base indisponible");
        couleur = p.danger.name();
    } else if (cx.modeDemo()) {
        texte = QStringLiteral("●  Mode local SQLite");
        couleur = p.alerte.name();
    } else {
        texte = QStringLiteral("●  Oracle connectée (%1)").arg(cx.dsn());
        couleur = p.succes.name();
    }
    if (m_lblEtatBase) {
        m_lblEtatBase->setText(texte);
        m_lblEtatBase->setStyleSheet(QStringLiteral("color:%1;font-weight:700;padding:0 12px;").arg(couleur));
    }
    if (m_lblEtatBaseLogin) {
        m_lblEtatBaseLogin->setText(texte);
        m_lblEtatBaseLogin->setStyleSheet(QStringLiteral("color:%1;font-weight:600;").arg(couleur));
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
    m_btnDeconnexion->setIcon(Apparence::icone("deconnexion", p.danger, 20));
    m_btnTheme->setIcon(Apparence::icone(Apparence::estSombre() ? "soleil" : "lune", p.texteDoux, 20));
    if (auto *b = m_pageLogin ? m_pageLogin->findChild<QPushButton *>("btnThemeLogin") : nullptr)
        b->setIcon(Apparence::icone(Apparence::estSombre() ? "soleil" : "lune", p.texteDoux, 20));
    if (m_editMdp) {
        if (auto *oeil = m_editMdp->findChild<QAction *>("actionOeil"))
            oeil->setIcon(Apparence::icone("oeil", p.texteFaible, 18));
    }
    if (auto *lc = m_pageLogin ? m_pageLogin->findChild<QLabel *>("lblConditions") : nullptr) {
        lc->setText(QStringLiteral("J'accepte les <a href='#' style='color:%1;font-weight:700;text-decoration:none'>"
                                   "conditions d'utilisation</a> de HACKNOVA")
                        .arg(p.accent.name()));
    }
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
    m_btnDeconnexion->setText(m_menuCompact ? QString() : m_btnDeconnexion->property("hn_texte").toString());
    majIcones();
    QTimer::singleShot(20, this, [this]() { deplacerIndicateur(false); });
}
