#include "settings.h"

#include "apparence.h"
#include "connection.h"
#include "employe.h"
#include "son.h"
#include <QSettings>
#include <QSlider>

#include <QApplication>
#include <QBuffer>
#include <QButtonGroup>
#include <QDebug>
#include <QFileInfo>
#include <algorithm>
#include <functional>
#include <QDateEdit>
#include <QFileDialog>
#include <QHash>
#include <QImageReader>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QRegularExpression>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

QString Session::initiales() const
{
    QString i = (prenom.left(1) + nom.left(1)).toUpper();
    return i.isEmpty() ? id.left(2).toUpper() : i;
}

// ===========================================================================
// Conditions d'utilisation (acceptation obligatoire à la connexion)
// ===========================================================================
namespace Conditions {

QString texteHtml()
{
    return QString(R"(
<h2>Conditions d'utilisation de HACKNOVA</h2>
<p><i>Version %1 — Équipe EL FALLEGA · ESPRIT</i></p>
<h3>1. Objet</h3>
<p>HACKNOVA est une application interne de gestion de hackathons (salles, employés, participants,
évaluateurs, sponsors, projets et dispositifs Arduino). Son accès est réservé aux personnes disposant
d'un compte valide.</p>
<h3>2. Compte et identifiants</h3>
<ul>
<li>Vos identifiants sont personnels et ne doivent pas être partagés.</li>
<li>Toute action réalisée avec votre compte est réputée effectuée par vous.</li>
<li>Déconnectez-vous ou verrouillez la session lorsque vous quittez votre poste.</li>
</ul>
<h3>3. Données personnelles</h3>
<ul>
<li>L'application traite des données de personnes (noms, e-mails, téléphones, CV, badges RFID, présences).
Ces données doivent être utilisées <b>uniquement</b> pour l'organisation du hackathon.</li>
<li>L'export (PDF, CSV) de données personnelles doit rester limité au strict nécessaire et
les fichiers produits doivent être conservés de façon sécurisée.</li>
<li>Toute personne concernée peut demander la consultation, la correction ou la suppression de ses données
auprès d'un administrateur.</li>
</ul>
<h3>4. Bon usage</h3>
<ul>
<li>Ne pas saisir de données fausses ou de contenus offensants.</li>
<li>Ne pas tenter d'accéder à un module hors de votre rôle.</li>
<li>Les dispositifs (Smart Room, lecteurs RFID, clavier) doivent être utilisés conformément à leur fonction.</li>
</ul>
<h3>5. Stockage local</h3>
<p>Seules vos préférences d'interface (thème, tableau de bord, notifications, identifiant mémorisé si
vous l'avez choisi, date d'acceptation de ces conditions) sont enregistrées sur ce poste.
Les données de gestion sont enregistrées dans la base Oracle de l'organisation.</p>
<h3>6. Acceptation</h3>
<p>En cochant « J'accepte les conditions d'utilisation », vous reconnaissez avoir lu et accepté ces conditions.
Leur refus empêche l'accès à l'application.</p>
)").arg(VERSION);
}

bool afficher(QWidget *parent, bool exigerAcceptation)
{
    QDialog dlg(parent);
    dlg.setProperty("hn", "dialogue");
    dlg.setWindowTitle("Conditions d'utilisation — HACKNOVA");
    dlg.resize(640, 620);
    auto *l = new QVBoxLayout(&dlg);
    l->setContentsMargins(22, 22, 22, 18);
    l->setSpacing(14);
    auto *txt = new QTextBrowser; txt->setProperty("hn", "texte");
    txt->setHtml(texteHtml());
    l->addWidget(txt, 1);
    auto *bas = new QHBoxLayout;
    QCheckBox *cb = nullptr;
    if (exigerAcceptation) {
        cb = new QCheckBox("J'ai lu et j'accepte les conditions d'utilisation");
        cb->setProperty("hn", "case");
        bas->addWidget(cb);
    }
    bas->addStretch();
    auto *fermer = new QPushButton(exigerAcceptation ? "Refuser" : "Fermer"); fermer->setProperty("hn", "secondaire");
    bas->addWidget(fermer);
    QObject::connect(fermer, &QPushButton::clicked, &dlg, &QDialog::reject);
    if (exigerAcceptation) {
        auto *ok = new QPushButton("Accepter et continuer"); ok->setProperty("hn", "primaire");
        ok->setEnabled(false);
        QObject::connect(cb, &QCheckBox::toggled, ok, &QPushButton::setEnabled);
        QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
        bas->addWidget(ok);
    }
    l->addLayout(bas);
    return dlg.exec() == QDialog::Accepted;
}

void enregistrerAcceptation(const QString &id)
{
    QSettings s;
    s.setValue(QString("conditions/v%1/%2").arg(VERSION).arg(id.trimmed().toUpper()), QDateTime::currentDateTime());
}

QDateTime dateAcceptation(const QString &id)
{
    QSettings s;
    return s.value(QString("conditions/v%1/%2").arg(VERSION).arg(id.trimmed().toUpper())).toDateTime();
}

} // namespace Conditions

// ===========================================================================
// Aide
// ===========================================================================
namespace Aide {
void afficher(QWidget *parent)
{
    const auto &p = Apparence::palette();
    QDialog dlg(parent);
    dlg.setProperty("hn", "dialogue");
    dlg.setWindowTitle("Centre d'aide — HACKNOVA");
    dlg.resize(660, 600);
    auto *l = new QVBoxLayout(&dlg);
    l->setContentsMargins(22, 22, 22, 18);
    auto *txt = new QTextBrowser; txt->setProperty("hn", "texte");
    auto raccourci = [&p](const QString &k, const QString &d) {
        return QString("<tr><td style='padding:4px 16px 4px 0'><code style='background:%1;padding:2px 6px'>%2</code></td><td>%3</td></tr>")
            .arg(p.carteAlt.name(), k, d);
    };
    txt->setHtml(QString(
        "<h2>Centre d'aide</h2>"
        "<h3>Raccourcis clavier</h3><table>%1</table>"
        "<h3>Modules</h3><ul>"
        "<li><b>Salles & Smart Room</b> : CRUD des salles, historique, affectation intelligente, export PDF, "
        "supervision Arduino (capteurs IR, LED, buzzer, afficheur) synchronisée avec Oracle.</li>"
        "<li><b>Employés & authentification</b> : CRUD, rôles, mot de passe oublié par e-mail, statistiques, assistant Ollama.</li>"
        "<li><b>Participants</b> : CRUD, CV (analyse), export PDF, clavier Arduino.</li>"
        "<li><b>Évaluateurs</b> : CRUD, emploi du temps, métiers (score, affectation), présence par badge RFID.</li>"
        "<li><b>Sponsors</b> : CRUD, Smart Pack, contrats PDF scellés, portail QR, RFID.</li>"
        "<li><b>Projets</b> : CRUD, calendrier intelligent, alertes, assistant, export PDF/ICS.</li></ul>"
        "<h3>Arduino</h3><p>Chaque dispositif garde son propre croquis (dossier <code>Arduino/</code>). "
        "Un port série ne peut être ouvert que par un seul module à la fois.</p>"
        "<h3>Base de données</h3><p>Base Oracle centrale (source ODBC <code>HACKNOVA</code>). "
        "L'état de compatibilité de chaque module est visible dans le tableau de bord.</p>")
        .arg(raccourci("Ctrl + K", "Recherche globale")
             + raccourci("Ctrl + 1 … 7", "Tableau de bord, Salles, Employés, Participants, Évaluateurs, Sponsors, Projets")
             + raccourci("Ctrl + T", "Basculer Mode Sombre / Mode Clair")
             + raccourci("Ctrl + ,", "Paramètres")
             + raccourci("Ctrl + P", "Profil")
             + raccourci("Ctrl + L", "Verrouiller la session")
             + raccourci("Ctrl + B", "Réduire / déplier la barre latérale")
             + raccourci("F5", "Actualiser le tableau de bord")
             + raccourci("F1", "Aide")));
    l->addWidget(txt);
    auto *ok = new QPushButton("Fermer"); ok->setProperty("hn", "primaire");
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    l->addWidget(ok, 0, Qt::AlignRight);
    dlg.exec();
}
}

// ===========================================================================
// Changement de mot de passe (classe Employe de Lina)
// ===========================================================================
bool changerMotDePasse(QWidget *parent, const Session &session)
{
    if (session.source != "EMPLOYE") {
        QMessageBox::information(parent, "Mot de passe",
                                 "Ce compte provient de la table UTILISATEURS (module Salle). "
                                 "Son mot de passe se gère directement dans la base Oracle.");
        return false;
    }
    QDialog dlg(parent);
    dlg.setProperty("hn", "dialogue");
    dlg.setWindowTitle("Changer mon mot de passe");
    dlg.setMinimumWidth(420);
    auto *l = new QVBoxLayout(&dlg);
    l->setContentsMargins(24, 22, 24, 20); l->setSpacing(10);
    auto *t = new QLabel("Changer mon mot de passe"); t->setProperty("hn", "h2");
    auto *st = new QLabel("Entre 6 et 50 caractères (règle du module Employés)."); st->setProperty("hn", "doux");
    l->addWidget(t); l->addWidget(st);
    auto champ = [&l](const QString &ph) {
        auto *e = new QLineEdit; e->setProperty("hn", "champ"); e->setEchoMode(QLineEdit::Password);
        e->setPlaceholderText(ph); l->addWidget(e); return e;
    };
    QLineEdit *ancien = champ("Mot de passe actuel");
    QLineEdit *nouveau = champ("Nouveau mot de passe");
    QLineEdit *confirme = champ("Confirmer le nouveau mot de passe");
    auto *err = new QLabel; err->setStyleSheet(QString("color:%1;").arg(Apparence::palette().danger.name()));
    err->setProperty("hn", "erreur"); err->setWordWrap(true);
    l->addWidget(err);
    auto *bas = new QHBoxLayout; bas->addStretch();
    auto *annuler = new QPushButton("Annuler"); annuler->setProperty("hn", "secondaire");
    auto *valider = new QPushButton("Enregistrer"); valider->setProperty("hn", "primaire");
    bas->addWidget(annuler); bas->addWidget(valider);
    l->addLayout(bas);
    QObject::connect(annuler, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(valider, &QPushButton::clicked, &dlg, [&]() {
        if (nouveau->text() != confirme->text()) { err->setText("Les deux nouveaux mots de passe ne correspondent pas."); return; }
        if (!Employe::authentifier(session.id, ancien->text())) { err->setText("Mot de passe actuel incorrect."); return; }
        Employe e;
        if (!Employe::trouver(session.id, e)) { err->setText("Employé introuvable dans Oracle."); return; }
        // trouver() ne lit pas IDSALLE / EMAIL : on les relit pour que modifier() les conserve
        QSqlQuery q;
        q.prepare("SELECT IDSALLE, EMAIL FROM EMPLOYE WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)");
        q.bindValue(":id", session.id);
        if (!q.exec() || !q.next()) { err->setText("Lecture impossible : " + q.lastError().text()); return; }
        e.setIdSalle(q.value(0).toString().trimmed());
        e.setEmail(q.value(1).toString().trimmed());
        e.setMdp(nouveau->text());
        const QString v = e.verifierSaisie();
        if (!v.isEmpty()) { err->setText(v); return; }
        if (!e.modifier()) { err->setText("Oracle : " + e.derniereErreur()); return; }
        dlg.accept();
    });
    if (dlg.exec() != QDialog::Accepted) return false;
    QMessageBox::information(parent, "Mot de passe", "Votre mot de passe a été modifié dans Oracle.");
    return true;
}

// ===========================================================================
// Page Paramètres
// ===========================================================================
static QLabel *etiquette(const QString &t, const char *role)
{
    auto *l = new QLabel(t); l->setProperty("hn", role); l->setWordWrap(true);
    return l;
}

Parametres::Parametres(QWidget *parent) : QWidget(parent)
{
    setProperty("hn", "contenu");
    auto *racine = new QVBoxLayout(this); racine->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea; scroll->setProperty("hn", "defil");
    scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame);
    racine->addWidget(scroll);
    auto *page = new QWidget; page->setProperty("hn", "contenu");
    scroll->setWidget(page);
    auto *v = new QVBoxLayout(page); v->setContentsMargins(32, 26, 32, 32); v->setSpacing(20);
    v->addWidget(etiquette("Paramètres", "titre"));
    v->addWidget(etiquette("Préférences de l'application HACKNOVA. Elles sont enregistrées sur ce poste uniquement.", "soustitre"));

    auto *grille = new QGridLayout; grille->setSpacing(16);
    grille->setColumnStretch(0, 1); grille->setColumnStretch(1, 1);
    v->addLayout(grille);
    QSettings s;
    QVBoxLayout *c = nullptr;

    // 1. Généraux
    grille->addWidget(section("dashboard", "Paramètres généraux", "Démarrage et comportement de l'application.", &c), 0, 0);
    {
        auto *row = new QHBoxLayout; row->addWidget(etiquette("Page après connexion", "texte")); row->addStretch();
        auto *cb = new QComboBox; cb->setProperty("hn", "choix");
        cb->addItem("Tableau de bord", "dashboard"); cb->addItem("Dernier module ouvert", "dernier");
        cb->setCurrentIndex(qMax(0, cb->findData(s.value("general/demarrage", "dashboard"))));
        connect(cb, &QComboBox::currentIndexChanged, this, [cb]() { QSettings().setValue("general/demarrage", cb->currentData()); });
        row->addWidget(cb); c->addLayout(row);
        auto *row2 = new QHBoxLayout; row2->addWidget(etiquette("Actualisation auto du tableau de bord (min, 0 = désactivée)", "texte")); row2->addStretch();
        auto *sp = new QSpinBox; sp->setProperty("hn", "choix"); sp->setRange(0, 60);
        sp->setValue(s.value("general/actualisation_min", 2).toInt());
        connect(sp, &QSpinBox::valueChanged, this, [this](int v) { QSettings().setValue("general/actualisation_min", v); emit preferencesChangees(); });
        row2->addWidget(sp); c->addLayout(row2);
        caseCochee("Demander confirmation avant de quitter", "general/confirmer_quitter", true, c);
    }

    // 2. Affichage
    grille->addWidget(section("soleil", "Préférences d'affichage", "Thème, animations et barre latérale.", &c), 0, 1);
    {
        auto *row = new QHBoxLayout; row->addWidget(etiquette("Thème", "texte")); row->addStretch();
        m_comboTheme = new QComboBox; m_comboTheme->setProperty("hn", "choix");
        m_comboTheme->addItem("Mode Sombre", "sombre"); m_comboTheme->addItem("Mode Clair", "clair");
        m_comboTheme->setCurrentIndex(Apparence::estSombre() ? 0 : 1);
        connect(m_comboTheme, &QComboBox::currentIndexChanged, this, [this]() {
            Apparence::definirMode(m_comboTheme->currentData().toString() == "clair" ? Apparence::Mode::Clair : Apparence::Mode::Sombre);
        });
        connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, [this]() {
            QSignalBlocker b(m_comboTheme); m_comboTheme->setCurrentIndex(Apparence::estSombre() ? 0 : 1);
        });
        row->addWidget(m_comboTheme); c->addLayout(row);

        // Choix du design : pastilles de couleur, appliquées immédiatement à toute l'application
        c->addWidget(etiquette("Design de l'interface", "texte"));
        auto *pastilles = new QHBoxLayout; pastilles->setSpacing(10);
        auto *groupe = new QButtonGroup(this); groupe->setExclusive(true);
        auto *nomChoisi = etiquette(Apparence::nomDesign(Apparence::design()) + " — "
                                    + Apparence::descriptionDesign(Apparence::design()), "doux");
        for (const QString &id : Apparence::designs()) {
            auto *b = new QPushButton; b->setObjectName("design_" + id);
            b->setProperty("hn", "pastille");   // couleurs déjà calculées : pas de conversion automatique
            b->setCheckable(true); b->setChecked(id == Apparence::design());
            b->setFixedSize(40, 40); b->setCursor(Qt::PointingHandCursor);
            b->setToolTip(Apparence::nomDesign(id) + " : " + Apparence::descriptionDesign(id));
            b->setStyleSheet(QString("QPushButton { border-radius:20px; border:3px solid transparent;"
                                     " background:qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 %1, stop:1 %2); }"
                                     "QPushButton:hover { border:3px solid rgba(255,255,255,0.35); }"
                                     "QPushButton:checked { border:3px solid %3; }")
                                 .arg(Apparence::couleurDesign(id, 0).name(), Apparence::couleurDesign(id, 1).name(),
                                      Apparence::palette().texte.name()));
            groupe->addButton(b);
            pastilles->addWidget(b);
            connect(b, &QPushButton::clicked, this, [id, nomChoisi]() {
                Apparence::definirDesign(id);
                nomChoisi->setText(Apparence::nomDesign(id) + " — " + Apparence::descriptionDesign(id));
            });
        }
        pastilles->addStretch();
        c->addLayout(pastilles);
        c->addWidget(nomChoisi);
        connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, [groupe, nomChoisi]() {
            nomChoisi->setText(Apparence::nomDesign(Apparence::design()) + " — " + Apparence::descriptionDesign(Apparence::design()));
            for (QAbstractButton *b : groupe->buttons()) {   // bordure de sélection lisible dans les deux modes
                QString st = b->styleSheet();
                st.replace(QRegularExpression("QPushButton:checked \\{ border:3px solid #[0-9a-fA-F]{6}; \\}"),
                           "QPushButton:checked { border:3px solid " + Apparence::palette().texte.name() + "; }");
                b->setStyleSheet(st);
                if (b->objectName() == "design_" + Apparence::design()) b->setChecked(true);
            }
        });

        caseCochee("Animations et transitions de pages", "affichage/animations", true, c);
        caseCochee("Barre latérale réduite (icônes seulement)", "affichage/menu_compact", false, c);
        c->addWidget(etiquette("En Mode Clair, les pages des modules sont converties automatiquement "
                               "(couleurs uniquement). Les graphiques dessinés par certains modules gardent leurs couleurs d'origine.", "faible"));
    }

    // 3. Langue
    grille->addWidget(section("langue", "Langue", "Langue de l'interface.", &c), 1, 0);
    {
        auto *row = new QHBoxLayout; row->addWidget(etiquette("Langue de l'interface", "texte")); row->addStretch();
        auto *cb = new QComboBox; cb->setProperty("hn", "choix"); cb->addItem("Français"); cb->setEnabled(false);
        row->addWidget(cb); c->addLayout(row);
        c->addWidget(etiquette("Seul le français est disponible : tous les modules d'origine ont été développés en français. "
                               "Une traduction demanderait de modifier les textes de chaque module.", "faible"));
    }

    // 4. Notifications
    grille->addWidget(section("cloche", "Notifications", "Alertes calculées à partir de la base Oracle.", &c), 1, 1);
    {
        caseCochee("Afficher les notifications (bandeaux)", "notifications/actives", true, c);
        caseCochee("Alerte de dépassement de capacité (Smart Room)", "notifications/capacite", true, c);
        caseCochee("Rappel des employés inactifs", "notifications/inactifs", true, c);
        caseCochee("Affectations de salles du jour", "notifications/affectations", true, c);
        caseCochee("Sons des notifications (carillon, succès, alertes)", "notifications/son", true, c);
        auto *rowSon = new QHBoxLayout;
        rowSon->addWidget(etiquette("Volume", "texte"));
        auto *volume = new QSlider(Qt::Horizontal); volume->setRange(0, 100); volume->setValue(Son::volume());
        volume->setMinimumWidth(140); volume->setCursor(Qt::PointingHandCursor);
        connect(volume, &QSlider::valueChanged, this, [](int v) { QSettings().setValue("notifications/volume", v); });
        connect(volume, &QSlider::sliderReleased, this, []() { Son::jouerToujours(Son::Notification); });
        auto *tester = new QPushButton("Tester"); tester->setProperty("hn", "secondaire"); tester->setCursor(Qt::PointingHandCursor);
        connect(tester, &QPushButton::clicked, this, []() {
            Son::jouerToujours(Son::Notification);
            QTimer::singleShot(900, []() { Son::jouerToujours(Son::Succes); });
            QTimer::singleShot(1700, []() { Son::jouerToujours(Son::Alerte); });
        });
        rowSon->addWidget(volume, 1); rowSon->addWidget(tester);
        c->addLayout(rowSon);
    }

    // 5. Tableau de bord
    grille->addWidget(section("dashboard", "Tableau de bord", "Choisissez les sections affichées.", &c), 2, 0);
    {
        const QList<QStringList> secs = {{"salles", "Occupation des salles"}, {"types", "Salles par type"},
                                         {"smart", "Smart Room · présences"}, {"activite", "Activité récente"},
                                         {"evenements", "Affectations à venir"}, {"systeme", "État du système"},
                                         {"roles", "Employés par rôle"}, {"schema", "Compatibilité base / modules"},
                                         {"actions", "Accès rapide"}};
        for (const QStringList &sec : secs) caseCochee(sec[1], "dashboard/" + sec[0], true, c);
    }

    // 6. Confidentialité
    grille->addWidget(section("oeil", "Confidentialité", "Ce qui est enregistré et envoyé.", &c), 2, 1);
    {
        caseCochee("Se souvenir de mon identifiant sur ce poste", "confidentialite/memoriser_id", true, c);
        c->addWidget(etiquette(QString("Préférences locales : <code>%1</code>").arg(s.fileName().toHtmlEscaped()), "faible"));
        c->addWidget(etiquette("• L'assistant du module Employés envoie vos questions et le schéma de la base (sans mots de passe) "
                               "au serveur Ollama local (localhost).<br>• Le portail QR du module Sponsors démarre un petit serveur web local.<br>"
                               "• Aucune donnée n'est envoyée ailleurs par la coque HACKNOVA.", "faible"));
        auto *b = new QPushButton("Effacer les préférences locales"); b->setProperty("hn", "secondaire");
        connect(b, &QPushButton::clicked, this, [this]() {
            if (QMessageBox::question(this, "Préférences", "Effacer toutes les préférences locales (thème, tableau de bord, "
                                      "identifiant mémorisé, acceptations des conditions) ?") != QMessageBox::Yes) return;
            QSettings().clear();
            QMessageBox::information(this, "Préférences", "Préférences effacées. Elles reprendront leurs valeurs par défaut.");
            emit preferencesChangees();
        });
        c->addWidget(b, 0, Qt::AlignLeft);
    }

    // 7. Sécurité
    grille->addWidget(section("bouclier", "Sécurité", "Protection de la session.", &c), 3, 0);
    {
        auto *row = new QHBoxLayout; row->addWidget(etiquette("Verrouillage après inactivité (min, 0 = jamais)", "texte")); row->addStretch();
        auto *sp = new QSpinBox; sp->setProperty("hn", "choix"); sp->setRange(0, 120);
        sp->setValue(s.value("securite/verrouillage_min", 15).toInt());
        connect(sp, &QSpinBox::valueChanged, this, [this](int v) { QSettings().setValue("securite/verrouillage_min", v); emit preferencesChangees(); });
        row->addWidget(sp); c->addLayout(row);
        auto *b = new QPushButton("Changer mon mot de passe"); b->setProperty("hn", "secondaire");
        connect(b, &QPushButton::clicked, this, [this]() { changerMotDePasse(this, m_session); });
        c->addWidget(b, 0, Qt::AlignLeft);
        c->addWidget(etiquette("Note : dans la conception actuelle de la base, les mots de passe des tables EMPLOYE et UTILISATEURS "
                               "sont comparés en clair. Le hachage est recommandé lors de la refonte de la base.", "faible"));
    }

    // 8. Session
    grille->addWidget(section("horloge", "Gestion de session", "Session en cours.", &c), 3, 1);
    {
        m_lblSession = etiquette("", "texte"); c->addWidget(m_lblSession);
        auto *b = new QPushButton("Se déconnecter"); b->setProperty("hn", "danger");
        connect(b, &QPushButton::clicked, this, &Parametres::deconnexionDemandee);
        c->addWidget(b, 0, Qt::AlignLeft);
        auto *t = new QTimer(this); connect(t, &QTimer::timeout, this, &Parametres::majSession); t->start(30000);
    }

    // 9. Base de données
    grille->addWidget(section("base", "Base de données", "Connexion Oracle partagée par tous les modules.", &c), 4, 0);
    {
        m_lblBase = etiquette("", "texte"); c->addWidget(m_lblBase);
        auto *row = new QHBoxLayout;
        auto *test = new QPushButton("Tester la connexion"); test->setProperty("hn", "secondaire");
        auto *rec = new QPushButton("Reconnecter"); rec->setProperty("hn", "secondaire");
        connect(test, &QPushButton::clicked, this, [this]() {
            const bool ok = Connection::createInstance().verifier(); majBase();
            QMessageBox::information(this, "Oracle", ok ? "La base Oracle répond." : "La base Oracle ne répond pas :\n" + Connection::createInstance().lastError());
        });
        connect(rec, &QPushButton::clicked, this, [this]() { Connection::createInstance().reconnect(); majBase(); });
        row->addWidget(test); row->addWidget(rec); row->addStretch();
        c->addLayout(row);
        if (Connection::createInstance().modeDemo()) {
            c->addWidget(etiquette("Mode démo hors ligne : aucune base Oracle n'est installée sur ce poste. Les données sont fictives "
                                   "et enregistrées localement ; vous pouvez tout ajouter, modifier et supprimer librement.", "faible"));
            auto *reinit = new QPushButton("Réinitialiser les données démo"); reinit->setProperty("hn", "secondaire");
            connect(reinit, &QPushButton::clicked, this, [this]() {
                if (QMessageBox::question(this, "Mode démo", "Recréer la base démo avec de nouvelles données fictives au prochain démarrage ?")
                    != QMessageBox::Yes) return;
                QSettings().setValue("demo/reinitialiser", true);
                QMessageBox::information(this, "Mode démo", "Les données démo seront recréées au prochain lancement de HACKNOVA.");
            });
            c->addWidget(reinit, 0, Qt::AlignLeft);
        }
    }

    // 10. À propos
    grille->addWidget(section("info", "À propos de HACKNOVA", "Application et modules.", &c), 4, 1);
    {
        c->addWidget(etiquette(QString("<b>HACKNOVA — Smart Hackathon Management System</b><br>Version %1 · Qt %2 · C++17<br>"
                                       "Plateforme de gestion de hackathons connectée à Oracle et aux objets connectés.<br><br>"
                                       "Salles & Smart Room · Employés & authentification · Participants<br>"
                                       "Évaluateurs & RFID · Sponsors & contrats scellés · Projets & calendrier")
                                   .arg(QCoreApplication::applicationVersion(), qVersion()), "texte"));
        auto *row = new QHBoxLayout;
        auto *cond = new QPushButton("Conditions d'utilisation"); cond->setProperty("hn", "secondaire");
        auto *aide = new QPushButton("Centre d'aide"); aide->setProperty("hn", "secondaire");
        connect(cond, &QPushButton::clicked, this, [this]() { Conditions::afficher(this, false); });
        connect(aide, &QPushButton::clicked, this, [this]() { Aide::afficher(this); });
        row->addWidget(cond); row->addWidget(aide); row->addStretch();
        c->addLayout(row);
    }
    v->addStretch();
    majBase();
}

QWidget *Parametres::section(const QString &icone, const QString &titre, const QString &description, QVBoxLayout **contenu)
{
    auto *f = new QFrame; f->setProperty("hn", "carte");
    auto *l = new QVBoxLayout(f); l->setContentsMargins(22, 18, 22, 20); l->setSpacing(12);
    auto *tete = new QHBoxLayout;
    auto *ic = new QLabel; ic->setPixmap(Apparence::icone(icone, Apparence::palette().accent, 20).pixmap(20, 20));
    ic->setProperty("hn_icone", icone);
    auto *col = new QVBoxLayout; col->setSpacing(2);
    col->addWidget(etiquette(titre, "h2")); col->addWidget(etiquette(description, "faible"));
    tete->addWidget(ic, 0, Qt::AlignTop); tete->addSpacing(6); tete->addLayout(col, 1);
    l->addLayout(tete);
    auto *sep = new QFrame; sep->setProperty("hn", "separateur"); l->addWidget(sep);
    *contenu = new QVBoxLayout; (*contenu)->setSpacing(10);
    l->addLayout(*contenu);
    l->addStretch();
    connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, ic, [ic, icone]() {
        ic->setPixmap(Apparence::icone(icone, Apparence::palette().accent, 20).pixmap(20, 20));
    });
    return f;
}

QCheckBox *Parametres::caseCochee(const QString &texte, const QString &cle, bool defaut, QVBoxLayout *l)
{
    auto *cb = new QCheckBox(texte); cb->setProperty("hn", "case");
    cb->setChecked(QSettings().value(cle, defaut).toBool());
    connect(cb, &QCheckBox::toggled, this, [this, cle](bool v) { QSettings().setValue(cle, v); emit preferencesChangees(); });
    l->addWidget(cb);
    return cb;
}

void Parametres::definirSession(const Session &s) { m_session = s; majSession(); }

void Parametres::majSession()
{
    if (!m_lblSession) return;
    if (!m_session.valide()) { m_lblSession->setText("Aucune session ouverte."); return; }
    const qint64 sec = m_session.debut.secsTo(QDateTime::currentDateTime());
    m_lblSession->setText(QString("Utilisateur : <b>%1</b> (%2)<br>Rôle : <b>%3</b><br>Authentification : table %4<br>"
                                  "Ouverte le %5 · depuis %6 h %7 min")
                              .arg(m_session.nomComplet().toHtmlEscaped(), m_session.id.toHtmlEscaped(),
                                   m_session.role.toHtmlEscaped(), m_session.source,
                                   m_session.debut.toString("dd/MM/yyyy à HH:mm"))
                              .arg(sec / 3600).arg((sec % 3600) / 60, 2, 10, QChar('0')));
}

void Parametres::majBase()
{
    Connection &cx = Connection::createInstance();
    const auto &p = Apparence::palette();
    m_lblBase->setText(QString("État : <b style='color:%1'>%2</b><br>Source ODBC : <b>%3</b><br>Utilisateur : <b>%4</b><br>Pilote : %5")
                           .arg((cx.isConnected() ? p.succes : p.danger).name(), cx.isConnected() ? "Connectée" : "Déconnectée",
                                cx.dsn().toHtmlEscaped(), cx.utilisateur().toHtmlEscaped())
                           .arg(cx.modeDemo() ? "SQLite intégrée (dialecte Oracle)" : "QODBC"));
}

// ===========================================================================
// Page Profil
// ===========================================================================
QPixmap avatarInitiales(const QString &initiales, int taille)
{
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(int(taille * dpr), int(taille * dpr)); pm.setDevicePixelRatio(dpr); pm.fill(Qt::transparent);
    QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, taille, taille); g.setColorAt(0, Apparence::teinte(QColor("#4338CA"))); g.setColorAt(1, Apparence::teinte(QColor("#A855F7")));
    p.setBrush(g); p.setPen(Qt::NoPen); p.drawEllipse(QRectF(0, 0, taille, taille));
    QFont f = qApp->font(); f.setBold(true); f.setPixelSize(int(taille * 0.38)); p.setFont(f);
    p.setPen(Qt::white); p.drawText(QRectF(0, 0, taille, taille), Qt::AlignCenter, initiales);
    return pm;
}


QPixmap imageRonde(const QImage &image, int taille)
{
    const qreal dpr = qApp->devicePixelRatio();
    QPixmap pm(int(taille * dpr), int(taille * dpr)); pm.setDevicePixelRatio(dpr); pm.fill(Qt::transparent);
    const int cote = qMin(image.width(), image.height());
    const QImage carre = image.copy((image.width() - cote) / 2, (image.height() - cote) / 2, cote, cote)
                             .scaled(int(taille * dpr), int(taille * dpr), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing); p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath cercle; cercle.addEllipse(QRectF(0, 0, taille, taille));
    p.setClipPath(cercle);
    p.drawImage(QRectF(0, 0, taille, taille), carre);
    return pm;
}

// ===========================================================================
// Table PROFIL_UTILISATEUR (Oracle)
// ===========================================================================
namespace {
QHash<QString, QByteArray> &cachePhotos() { static QHash<QString, QByteArray> c; return c; }
QVariant texteOuNull(const QString &t) { return t.trimmed().isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(t.trimmed()); }
}

namespace ProfilBase {
DonneesProfil charger(const QString &idCompte)
{
    DonneesProfil d;
    QSqlQuery q(Connection::createInstance().database());
    q.prepare("SELECT TELEPHONE, DATE_NAISSANCE, ADRESSE, VILLE, POSTE, DEPARTEMENT, COMPETENCES, LANGUES, "
              "LINKEDIN, GITHUB, BIO, DATE_MAJ, PHOTO FROM PROFIL_UTILISATEUR WHERE ID_COMPTE = ?");
    q.addBindValue(idCompte.trimmed().toUpper());
    if (!q.exec()) { qWarning().noquote() << "Profil (lecture) :" << q.lastError().text(); return d; }
    if (!q.next()) return d;
    d.existe = true;
    d.telephone = q.value(0).toString(); d.naissance = q.value(1).toDate(); d.adresse = q.value(2).toString();
    d.ville = q.value(3).toString(); d.poste = q.value(4).toString(); d.departement = q.value(5).toString();
    d.competences = q.value(6).toString(); d.langues = q.value(7).toString(); d.linkedin = q.value(8).toString();
    d.github = q.value(9).toString(); d.bio = q.value(10).toString(); d.miseAJour = q.value(11).toDateTime();
    d.photo = q.value(12).toByteArray();
    cachePhotos()[idCompte.trimmed().toUpper()] = d.photo;
    return d;
}

static bool assurerLigne(const Session &s, QString *erreur)
{
    QSqlDatabase db = Connection::createInstance().database();
    QSqlQuery q(db);
    q.prepare("SELECT COUNT(*) FROM PROFIL_UTILISATEUR WHERE ID_COMPTE = ?");
    q.addBindValue(s.id.trimmed().toUpper());
    if (!q.exec() || !q.next()) { if (erreur) *erreur = q.lastError().text(); return false; }
    if (q.value(0).toInt() > 0) return true;
    QSqlQuery ins(db);
    ins.prepare("INSERT INTO PROFIL_UTILISATEUR (ID_COMPTE, SOURCE_COMPTE) VALUES (?, ?)");
    ins.addBindValue(s.id.trimmed().toUpper());
    ins.addBindValue(s.source == "UTILISATEURS" ? "UTILISATEURS" : "EMPLOYE");
    if (!ins.exec()) { if (erreur) *erreur = ins.lastError().text(); return false; }
    return true;
}

bool enregistrer(const Session &s, const DonneesProfil &d, QString *erreur)
{
    if (!assurerLigne(s, erreur)) return false;
    QSqlQuery q(Connection::createInstance().database());
    q.prepare("UPDATE PROFIL_UTILISATEUR SET TELEPHONE = ?, DATE_NAISSANCE = ?, ADRESSE = ?, VILLE = ?, POSTE = ?, "
              "DEPARTEMENT = ?, COMPETENCES = ?, LANGUES = ?, LINKEDIN = ?, GITHUB = ?, BIO = ?, DATE_MAJ = SYSTIMESTAMP "
              "WHERE ID_COMPTE = ?");
    q.addBindValue(texteOuNull(d.telephone));
    q.addBindValue(d.naissance.isValid() ? QVariant(d.naissance) : QVariant(QMetaType(QMetaType::QDate)));
    q.addBindValue(texteOuNull(d.adresse)); q.addBindValue(texteOuNull(d.ville));
    q.addBindValue(texteOuNull(d.poste)); q.addBindValue(texteOuNull(d.departement));
    q.addBindValue(texteOuNull(d.competences)); q.addBindValue(texteOuNull(d.langues));
    q.addBindValue(texteOuNull(d.linkedin)); q.addBindValue(texteOuNull(d.github));
    q.addBindValue(texteOuNull(d.bio));
    q.addBindValue(s.id.trimmed().toUpper());
    if (!q.exec()) { if (erreur) *erreur = q.lastError().text(); return false; }
    return true;
}

bool enregistrerPhoto(const Session &s, const QByteArray &photo, QString *erreur)
{
    if (!assurerLigne(s, erreur)) return false;
    QSqlQuery q(Connection::createInstance().database());
    if (photo.isEmpty()) {
        q.prepare("UPDATE PROFIL_UTILISATEUR SET PHOTO = NULL, DATE_MAJ = SYSTIMESTAMP WHERE ID_COMPTE = ?");
    } else {
        q.prepare("UPDATE PROFIL_UTILISATEUR SET PHOTO = ?, DATE_MAJ = SYSTIMESTAMP WHERE ID_COMPTE = ?");
        q.addBindValue(photo);
    }
    q.addBindValue(s.id.trimmed().toUpper());
    if (!q.exec()) { if (erreur) *erreur = q.lastError().text(); return false; }
    cachePhotos()[s.id.trimmed().toUpper()] = photo;
    return true;
}
} // namespace ProfilBase

QPixmap photoCompte(const Session &s, int taille, bool rechargerDepuisBase)
{
    const QString cle = s.id.trimmed().toUpper();
    if (rechargerDepuisBase || !cachePhotos().contains(cle)) ProfilBase::charger(cle);
    const QByteArray data = cachePhotos().value(cle);
    QImage img;
    if (!data.isEmpty() && img.loadFromData(data)) return imageRonde(img, taille);
    return avatarInitiales(s.initiales(), taille);
}

// ===========================================================================
// Page Profil
// ===========================================================================
namespace {
// Carte "héros" : bannière en dégradé en haut, fond de carte en bas
class CarteHeros : public QFrame
{
public:
    using QFrame::QFrame;
protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto &p = Apparence::palette();
        QPainter g(this); g.setRenderHint(QPainter::Antialiasing);
        QPainterPath fond; fond.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 18, 18);
        g.fillPath(fond, p.carte);
        g.setClipPath(fond);
        QLinearGradient lg(0, 0, width(), 140);
        lg.setColorAt(0, Apparence::teinte(QColor("#1E1B4B"))); lg.setColorAt(0.55, Apparence::teinte(QColor("#4338CA"))); lg.setColorAt(1, Apparence::teinte(QColor("#A855F7")));
        g.fillRect(QRectF(0, 0, width(), 140), lg);
        QPainterPath banniere; banniere.addRect(QRectF(0, 0, width(), 140));
        g.setClipPath(fond.intersected(banniere));
        g.setPen(Qt::NoPen);
        g.setBrush(QColor(255, 255, 255, 18)); g.drawEllipse(QPointF(width() - 120, 10), 120, 120);
        g.setBrush(QColor(255, 255, 255, 10)); g.drawEllipse(QPointF(width() * 0.45, 150), 90, 90);
        g.setBrush(QColor(255, 255, 255, 30));
        for (int x = 30; x < width() * 0.35; x += 26) for (int y = 22; y < 120; y += 26) g.drawEllipse(QPointF(x, y), 1.3, 1.3);
        g.setClipping(false);
        g.setPen(QPen(p.bordure, 1)); g.setBrush(Qt::NoBrush); g.drawPath(fond);
    }
};

QLabel *etiq(const QString &t, const char *role, bool wrap = true)
{
    auto *l = new QLabel(t); l->setProperty("hn", role); l->setWordWrap(wrap); return l;
}
} // namespace

Profil::Profil(QWidget *parent) : QWidget(parent)
{
    setProperty("hn", "contenu");
    auto *racine = new QVBoxLayout(this); racine->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea; scroll->setProperty("hn", "defil");
    scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame);
    racine->addWidget(scroll);
    auto *page = new QWidget; page->setProperty("hn", "contenu");
    scroll->setWidget(page);
    m_contenu = new QVBoxLayout(page); m_contenu->setContentsMargins(32, 22, 32, 28); m_contenu->setSpacing(18);
    connect(&Apparence::Notificateur::instance(), &Apparence::Notificateur::modeChange, this, [this]() {
        if (!m_modifie) reconstruire();
    });
}

void Profil::definirSession(const Session &s) { m_session = s; reconstruire(); }

QLineEdit *Profil::champ(const QString &valeur, const QString &placeholder, int max, bool lectureSeule)
{
    auto *e = new QLineEdit(valeur); e->setProperty("hn", "champ");
    e->setPlaceholderText(placeholder); e->setMaxLength(max); e->setReadOnly(lectureSeule);
    connect(e, &QLineEdit::textEdited, this, &Profil::marquerModifie);
    return e;
}

void Profil::marquerModifie()
{
    m_modifie = true;
    if (m_btnEnregistrer) m_btnEnregistrer->setEnabled(true);
    if (m_btnAnnuler) m_btnAnnuler->setEnabled(true);
    if (m_lblErreur) m_lblErreur->clear();
    majCompletion();
}

void Profil::majCompletion()
{
    if (!m_barreCompletion) return;
    const QList<bool> remplis = {
        !m_nom->text().trimmed().isEmpty(), !m_prenom->text().trimmed().isEmpty(), !m_email->text().trimmed().isEmpty(),
        !m_tel->text().trimmed().isEmpty(), m_naissance->date() > m_naissance->minimumDate(),
        !m_adresse->text().trimmed().isEmpty(), !m_ville->text().trimmed().isEmpty(), !m_poste->text().trimmed().isEmpty(),
        !m_departement->text().trimmed().isEmpty(), !m_competences->text().trimmed().isEmpty(),
        !m_langues->text().trimmed().isEmpty(), !m_linkedin->text().trimmed().isEmpty() || !m_github->text().trimmed().isEmpty(),
        !m_bio->toPlainText().trimmed().isEmpty(), !m_donnees.photo.isEmpty()};
    const int n = int(std::count(remplis.begin(), remplis.end(), true));
    const int pct = n * 100 / int(remplis.size());
    m_barreCompletion->setValue(pct);
    m_lblCompletion->setText(QString("Profil complété à <b>%1 %</b>%2").arg(pct)
                                 .arg(pct == 100 ? " · Excellent !" : " · complétez les champs vides"));

    // Aperçu des compétences sous forme d'étiquettes
    if (m_tags && m_tags->layout()) {
        QLayout *l = m_tags->layout();
        while (QLayoutItem *it = l->takeAt(0)) { delete it->widget(); delete it; }
        const QStringList comps = m_competences->text().split(QRegularExpression("[,;]"), Qt::SkipEmptyParts);
        int k = 0;
        for (const QString &c : comps) { if (++k > 8) break; l->addWidget(etiq(c.trimmed(), "tag", false)); }
        static_cast<QHBoxLayout *>(l)->addStretch();
    }
}

void Profil::reconstruire()
{
    // vider la page
    std::function<void(QLayout *)> vider = [&vider](QLayout *l) {
        while (QLayoutItem *it = l->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            if (it->layout()) vider(it->layout());
            delete it;
        }
    };
    vider(m_contenu);
    m_modifie = false;
    m_barreCompletion = nullptr;
    const auto &p = Apparence::palette();
    if (!m_session.valide()) { m_contenu->addWidget(etiq("Mon profil", "titre")); m_contenu->addStretch(); return; }

    // ---- Données Oracle : EMPLOYE (Lina) + SALLE (Rayen) + PROFIL_UTILISATEUR
    QString email = m_session.email, salle, statut = m_session.statut;
    const bool employe = m_session.source == "EMPLOYE";
    if (employe) {
        QSqlQuery q;
        q.prepare("SELECT E.NOM, E.PRENOM, E.EMAIL, E.IDSALLE, S.NOM_SALLE, E.STATUT, E.ROLE FROM EMPLOYE E "
                  "LEFT JOIN SALLE S ON TO_CHAR(S.ID_SALLE) = TRIM(E.IDSALLE) "
                  "WHERE UPPER(TRIM(E.IDEMPLOYE)) = UPPER(:id)");
        q.bindValue(":id", m_session.id);
        if (q.exec() && q.next()) {
            m_session.nom = q.value(0).toString().trimmed(); m_session.prenom = q.value(1).toString().trimmed();
            email = q.value(2).toString().trimmed();
            salle = q.value(4).toString().trimmed().isEmpty() ? q.value(3).toString().trimmed() : q.value(4).toString().trimmed();
            statut = q.value(5).toString().trimmed(); m_session.role = q.value(6).toString().trimmed();
            m_session.email = email;
        }
    }
    m_donnees = ProfilBase::charger(m_session.id);

    // ---- Héros : bannière, photo, identité, complétion
    auto *heros = new CarteHeros; heros->setMinimumHeight(250);
    auto *hh = new QHBoxLayout(heros); hh->setContentsMargins(30, 78, 30, 24); hh->setSpacing(22);
    auto *colAvatar = new QVBoxLayout; colAvatar->setSpacing(8);
    m_avatar = new QLabel; m_avatar->setFixedSize(132, 132); m_avatar->setAlignment(Qt::AlignCenter);
    m_avatar->setStyleSheet(QString("background:%1; border:4px solid %1; border-radius:66px;").arg(p.carte.name()));
    m_avatar->setPixmap(photoCompte(m_session, 122));
    colAvatar->addWidget(m_avatar, 0, Qt::AlignHCenter);
    auto *rowPhoto = new QHBoxLayout; rowPhoto->setSpacing(6);
    auto *btnPhoto = new QPushButton(" Photo"); btnPhoto->setProperty("hn", "secondaire");
    btnPhoto->setIcon(Apparence::icone("camera", p.texte, 16)); btnPhoto->setCursor(Qt::PointingHandCursor);
    btnPhoto->setToolTip("Choisir une photo de profil (PNG, JPG, BMP, WEBP · 10 Mo max)");
    btnPhoto->setObjectName("btnProfilPhoto");
    m_btnRetirerPhoto = new QPushButton; m_btnRetirerPhoto->setProperty("hn", "secondaire");
    m_btnRetirerPhoto->setIcon(Apparence::icone("poubelle", p.danger, 16)); m_btnRetirerPhoto->setToolTip("Retirer la photo");
    m_btnRetirerPhoto->setCursor(Qt::PointingHandCursor);
    m_btnRetirerPhoto->setEnabled(!m_donnees.photo.isEmpty());
    connect(btnPhoto, &QPushButton::clicked, this, &Profil::choisirPhoto);
    connect(m_btnRetirerPhoto, &QPushButton::clicked, this, &Profil::retirerPhoto);
    rowPhoto->addWidget(btnPhoto); rowPhoto->addWidget(m_btnRetirerPhoto);
    colAvatar->addLayout(rowPhoto);
    hh->addLayout(colAvatar);

    auto *colId = new QVBoxLayout; colId->setSpacing(6);
    colId->addSpacing(58);
    auto *nom = etiq(m_session.nomComplet(), "titre", false); nom->setStyleSheet("font-size:26px;");
    colId->addWidget(nom);
    colId->addWidget(etiq(QString("<span style='background:%1;color:#FFFFFF;border-radius:6px'>&nbsp;%2&nbsp;</span>"
                                  "&nbsp;&nbsp;<span style='color:%3'>●</span> %4"
                                  "&nbsp;&nbsp;·&nbsp;&nbsp;%5%6")
                              .arg(p.secondaire.name(), m_session.role.toHtmlEscaped(),
                                   (statut == "Inactif" ? p.danger : p.succes).name(),
                                   statut.isEmpty() ? "Actif" : statut.toHtmlEscaped(), m_session.id.toHtmlEscaped(),
                                   m_donnees.poste.isEmpty() ? QString() : "&nbsp;&nbsp;·&nbsp;&nbsp;" + m_donnees.poste.toHtmlEscaped()),
                          "doux"));
    if (!email.isEmpty() || !m_donnees.ville.isEmpty())
        colId->addWidget(etiq(QStringList({email, m_donnees.ville}).filter(QRegularExpression("\\S")).join("  ·  ").toHtmlEscaped(), "faible"));
    colId->addStretch();
    hh->addLayout(colId, 1);

    auto *colComp = new QVBoxLayout; colComp->setSpacing(8);
    colComp->addSpacing(62);
    m_lblCompletion = etiq("", "doux", false);
    m_barreCompletion = new QProgressBar; m_barreCompletion->setProperty("hn", "barre");
    m_barreCompletion->setRange(0, 100); m_barreCompletion->setFixedWidth(260); m_barreCompletion->setTextVisible(false);
    colComp->addWidget(m_lblCompletion); colComp->addWidget(m_barreCompletion);
    m_lblMaj = etiq(m_donnees.miseAJour.isValid() ? "Mis à jour le " + m_donnees.miseAJour.toString("dd/MM/yyyy à HH:mm")
                                                  : "Profil jamais complété", "faible", false);
    colComp->addWidget(m_lblMaj);
    colComp->addStretch();
    hh->addLayout(colComp);
    m_contenu->addWidget(heros);

    // ---- Cartes de saisie
    auto carte = [&](const QString &icone, const QString &titre, const QString &sousTitre, QFormLayout **form) {
        auto *f = new QFrame; f->setProperty("hn", "carte");
        auto *l = new QVBoxLayout(f); l->setContentsMargins(24, 20, 24, 22); l->setSpacing(12);
        auto *t = new QHBoxLayout; t->setSpacing(10);
        auto *ic = new QLabel; ic->setFixedSize(36, 36); ic->setAlignment(Qt::AlignCenter);
        ic->setStyleSheet(QString("background:rgba(%1,%2,%3,40); border-radius:10px;")
                              .arg(p.secondaire.red()).arg(p.secondaire.green()).arg(p.secondaire.blue()));
        ic->setPixmap(Apparence::icone(icone, p.accent, 20).pixmap(20, 20));
        auto *ct = new QVBoxLayout; ct->setSpacing(1);
        ct->addWidget(etiq(titre, "h2", false)); ct->addWidget(etiq(sousTitre, "faible", false));
        t->addWidget(ic); t->addLayout(ct, 1);
        l->addLayout(t);
        auto *sep = new QFrame; sep->setProperty("hn", "separateur"); l->addWidget(sep);
        *form = new QFormLayout; (*form)->setHorizontalSpacing(18); (*form)->setVerticalSpacing(10);
        (*form)->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        (*form)->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        l->addLayout(*form); l->addStretch();
        return f;
    };
    auto *grille = new QGridLayout; grille->setSpacing(18);
    grille->setColumnStretch(0, 1); grille->setColumnStretch(1, 1);
    QFormLayout *f = nullptr;

    const QString sourceNom = employe ? "table EMPLOYE" : "compte UTILISATEURS (non modifiable ici)";
    grille->addWidget(carte("profil", "Informations personnelles", "Identité et coordonnées · " + sourceNom, &f), 0, 0);
    m_nom = champ(employe ? m_session.nom : QString(), "Nom", 50, !employe);
    m_prenom = champ(employe ? m_session.prenom : QString(), "Prénom", 50, !employe);
    m_email = champ(email, "prenom.nom@exemple.com", 100, !employe);
    m_tel = champ(m_donnees.telephone, "+216 20 123 456", 30);
    m_naissance = new QDateEdit; m_naissance->setProperty("hn", "champ");
    m_naissance->setCalendarPopup(true); m_naissance->setDisplayFormat("dd/MM/yyyy");
    m_naissance->setMinimumDate(QDate(1900, 1, 1)); m_naissance->setMaximumDate(QDate::currentDate());
    m_naissance->setSpecialValueText("Non renseignée");
    m_naissance->setDate(m_donnees.naissance.isValid() ? m_donnees.naissance : m_naissance->minimumDate());
    connect(m_naissance, &QDateEdit::dateChanged, this, &Profil::marquerModifie);
    m_adresse = champ(m_donnees.adresse, "Rue, numéro…", 200);
    m_ville = champ(m_donnees.ville, "Tunis, Ariana, Sousse…", 80);
    f->addRow(etiq("Nom", "doux", false), m_nom);
    f->addRow(etiq("Prénom", "doux", false), m_prenom);
    f->addRow(etiq("E-mail", "doux", false), m_email);
    f->addRow(etiq("Téléphone", "doux", false), m_tel);
    f->addRow(etiq("Date de naissance", "doux", false), m_naissance);
    f->addRow(etiq("Adresse", "doux", false), m_adresse);
    f->addRow(etiq("Ville", "doux", false), m_ville);

    grille->addWidget(carte("travail", "Informations professionnelles", "Poste, équipe et savoir-faire", &f), 0, 1);
    m_poste = champ(m_donnees.poste, "ex. Coordinateur logistique", 100);
    m_departement = champ(m_donnees.departement, "ex. Organisation, Jury, Technique…", 100);
    auto *salleE = champ(salle.isEmpty() ? "Non affecté" : salle, "", 100, true);
    salleE->setToolTip("Salle affectée dans le module Employés (modifiable par un Administrateur)");
    auto *roleE = champ(m_session.role, "", 50, true);
    m_competences = champ(m_donnees.competences, "Séparées par des virgules : Qt, Oracle, Arduino…", 500);
    m_langues = champ(m_donnees.langues, "Arabe, Français, Anglais…", 200);
    m_tags = new QWidget; auto *tl = new QHBoxLayout(m_tags); tl->setContentsMargins(0, 0, 0, 0); tl->setSpacing(6);
    f->addRow(etiq("Poste", "doux", false), m_poste);
    f->addRow(etiq("Département", "doux", false), m_departement);
    f->addRow(etiq("Rôle", "doux", false), roleE);
    f->addRow(etiq("Salle affectée", "doux", false), salleE);
    f->addRow(etiq("Compétences", "doux", false), m_competences);
    f->addRow(QString(), m_tags);
    f->addRow(etiq("Langues", "doux", false), m_langues);

    grille->addWidget(carte("lien", "Présentation & liens", "Visible dans votre profil HACKNOVA", &f), 1, 0);
    m_linkedin = champ(m_donnees.linkedin, "https://www.linkedin.com/in/…", 200);
    m_github = champ(m_donnees.github, "https://github.com/…", 200);
    m_bio = new QPlainTextEdit(m_donnees.bio); m_bio->setProperty("hn", "champ");
    m_bio->setPlaceholderText("Quelques mots sur vous, votre rôle dans le hackathon…");
    m_bio->setFixedHeight(110);
    m_lblCompteurBio = etiq("", "faible", false); m_lblCompteurBio->setAlignment(Qt::AlignRight);
    auto majCompteur = [this]() {
        const int n = int(m_bio->toPlainText().size());
        m_lblCompteurBio->setText(QString("%1 / 1000").arg(n));
        m_lblCompteurBio->setStyleSheet(n > 1000 ? QString("color:%1;").arg(Apparence::palette().danger.name()) : QString());
    };
    connect(m_bio, &QPlainTextEdit::textChanged, this, [this, majCompteur]() { majCompteur(); if (m_bio->hasFocus()) marquerModifie(); });
    majCompteur();
    f->addRow(etiq("LinkedIn", "doux", false), m_linkedin);
    f->addRow(etiq("GitHub", "doux", false), m_github);
    f->addRow(etiq("Bio", "doux", false), m_bio);
    f->addRow(QString(), m_lblCompteurBio);

    grille->addWidget(carte("bouclier", "Compte & sécurité", "Session et accès", &f), 1, 1);
    const QDateTime acc = Conditions::dateAcceptation(m_session.id);
    const QDateTime dernier = QSettings().value("session/precedente/" + m_session.id.toUpper()).toDateTime();
    const QList<QPair<QString, QString>> infos = {
        {"Authentification", "Table " + m_session.source},
        {"Session ouverte", m_session.debut.toString("dd/MM/yyyy à HH:mm")},
        {"Connexion précédente", dernier.isValid() ? dernier.toString("dd/MM/yyyy à HH:mm") : "Première connexion sur ce poste"},
        {"Conditions acceptées", acc.isValid() ? acc.toString("dd/MM/yyyy à HH:mm") + QString(" (v%1)").arg(Conditions::VERSION) : "—"}};
    for (const auto &i : infos) f->addRow(etiq(i.first, "doux", false), etiq(i.second.toHtmlEscaped(), "texte"));
    auto *rowSec = new QHBoxLayout; rowSec->setSpacing(8);
    auto *mdp = new QPushButton("Changer mon mot de passe"); mdp->setProperty("hn", "secondaire");
    mdp->setIcon(Apparence::icone("cle", p.texte, 16)); mdp->setEnabled(employe);
    auto *cond = new QPushButton("Conditions"); cond->setProperty("hn", "secondaire");
    auto *param = new QPushButton("Paramètres"); param->setProperty("hn", "secondaire");
    connect(mdp, &QPushButton::clicked, this, [this]() { changerMotDePasse(this, m_session); });
    connect(cond, &QPushButton::clicked, this, [this]() { Conditions::afficher(this, false); });
    connect(param, &QPushButton::clicked, this, &Profil::ouvrirParametres);
    rowSec->addWidget(mdp); rowSec->addWidget(cond); rowSec->addWidget(param); rowSec->addStretch();
    f->addRow(rowSec);
    m_contenu->addLayout(grille);

    // ---- Barre d'actions
    auto *barre = new QFrame; barre->setProperty("hn", "carte");
    auto *bl = new QHBoxLayout(barre); bl->setContentsMargins(20, 12, 20, 12); bl->setSpacing(10);
    m_lblErreur = etiq("", "erreur");
    bl->addWidget(m_lblErreur, 1);
    auto *dec = new QPushButton("Se déconnecter"); dec->setProperty("hn", "danger");
    connect(dec, &QPushButton::clicked, this, &Profil::deconnexionDemandee);
    m_btnAnnuler = new QPushButton("Annuler les modifications"); m_btnAnnuler->setProperty("hn", "secondaire");
    m_btnEnregistrer = new QPushButton(" Enregistrer le profil"); m_btnEnregistrer->setProperty("hn", "primaire");
    m_btnEnregistrer->setObjectName("btnProfilEnregistrer");
    m_btnEnregistrer->setIcon(Apparence::icone("enregistrer", QColor("#FFFFFF"), 16));
    m_btnAnnuler->setEnabled(false); m_btnEnregistrer->setEnabled(false);
    connect(m_btnAnnuler, &QPushButton::clicked, this, &Profil::reconstruire);
    connect(m_btnEnregistrer, &QPushButton::clicked, this, &Profil::enregistrer);
    bl->addWidget(dec); bl->addWidget(m_btnAnnuler); bl->addWidget(m_btnEnregistrer);
    m_contenu->addWidget(barre);
    m_contenu->addStretch();
    connect(m_competences, &QLineEdit::textChanged, this, &Profil::majCompletion);
    majCompletion();
}

void Profil::enregistrer()
{
    auto erreur = [this](const QString &t) { m_lblErreur->setText(t); };
    const bool employe = m_session.source == "EMPLOYE";

    // Contrôles de saisie
    static const QRegularExpression reTel("^\\+?[0-9][0-9 ]{7,18}$");
    static const QRegularExpression reUrl("^https?://\\S+\\.\\S+$");
    if (!m_tel->text().trimmed().isEmpty() && !reTel.match(m_tel->text().trimmed()).hasMatch())
        return erreur("Téléphone invalide : 8 chiffres minimum (ex. +216 20 123 456).");
    for (QLineEdit *u : {m_linkedin, m_github})
        if (!u->text().trimmed().isEmpty() && !reUrl.match(u->text().trimmed()).hasMatch())
            return erreur("Lien invalide : il doit commencer par http:// ou https://");
    const bool dateRenseignee = m_naissance->date() > m_naissance->minimumDate();
    if (dateRenseignee) {
        const int age = m_naissance->date().daysTo(QDate::currentDate()) / 365;
        if (age < 16 || age > 100) return erreur("Date de naissance invalide (âge entre 16 et 100 ans).");
    }
    if (m_bio->toPlainText().size() > 1000) return erreur("La bio dépasse 1000 caractères.");

    // 1) EMPLOYE (règles et requête de Lina : verifierSaisie + modifier)
    if (employe) {
        Employe e;
        if (!Employe::trouver(m_session.id, e)) return erreur("Employé introuvable dans Oracle.");
        QSqlQuery q;
        q.prepare("SELECT IDSALLE FROM EMPLOYE WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)");
        q.bindValue(":id", m_session.id);
        if (q.exec() && q.next()) e.setIdSalle(q.value(0).toString().trimmed());
        e.setNom(m_nom->text().trimmed()); e.setPrenom(m_prenom->text().trimmed()); e.setEmail(m_email->text().trimmed());
        const QString v = e.verifierSaisie();
        if (!v.isEmpty()) return erreur(v);
        if (!e.modifier()) return erreur("Oracle (EMPLOYE) : " + e.derniereErreur());
        m_session.nom = e.getNom(); m_session.prenom = e.getPrenom(); m_session.email = e.getEmail();
    }

    // 2) PROFIL_UTILISATEUR
    DonneesProfil d = m_donnees;
    d.telephone = m_tel->text(); d.naissance = dateRenseignee ? m_naissance->date() : QDate();
    d.adresse = m_adresse->text(); d.ville = m_ville->text(); d.poste = m_poste->text();
    d.departement = m_departement->text(); d.competences = m_competences->text(); d.langues = m_langues->text();
    d.linkedin = m_linkedin->text(); d.github = m_github->text(); d.bio = m_bio->toPlainText();
    QString err;
    if (!ProfilBase::enregistrer(m_session, d, &err)) return erreur("Oracle (PROFIL_UTILISATEUR) : " + err);

    emit sessionModifiee(m_session);
    reconstruire();
    m_lblErreur->setStyleSheet(QString("color:%1;").arg(Apparence::palette().succes.name()));
    m_lblErreur->setText("✓ Profil enregistré dans Oracle.");
}

void Profil::choisirPhoto()
{
    const QString fichier = QFileDialog::getOpenFileName(this, "Choisir une photo de profil", QString(),
                                                         "Images (*.png *.jpg *.jpeg *.bmp *.webp)");
    if (fichier.isEmpty()) return;
    if (QFileInfo(fichier).size() > 10 * 1024 * 1024) { m_lblErreur->setText("Image trop lourde (10 Mo maximum)."); return; }
    QImageReader lecteur(fichier); lecteur.setAutoTransform(true);
    QImage img = lecteur.read();
    if (img.isNull()) { m_lblErreur->setText("Image illisible : " + lecteur.errorString()); return; }
    // recadrage carré centré, 320 px, JPEG (≈ 20-40 Ko dans Oracle)
    const int cote = qMin(img.width(), img.height());
    img = img.copy((img.width() - cote) / 2, (img.height() - cote) / 2, cote, cote)
              .scaled(320, 320, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB32);
    QByteArray data; QBuffer buf(&data); buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPG", 90);
    QString err;
    if (!ProfilBase::enregistrerPhoto(m_session, data, &err)) { m_lblErreur->setText("Oracle (photo) : " + err); return; }
    m_donnees.photo = data;
    m_avatar->setPixmap(photoCompte(m_session, 122));
    m_btnRetirerPhoto->setEnabled(true);
    majCompletion();
    emit sessionModifiee(m_session);
}

void Profil::retirerPhoto()
{
    if (QMessageBox::question(this, "Photo de profil", "Retirer votre photo de profil ?") != QMessageBox::Yes) return;
    QString err;
    if (!ProfilBase::enregistrerPhoto(m_session, QByteArray(), &err)) { m_lblErreur->setText("Oracle (photo) : " + err); return; }
    m_donnees.photo.clear();
    m_avatar->setPixmap(photoCompte(m_session, 122));
    m_btnRetirerPhoto->setEnabled(false);
    majCompletion();
    emit sessionModifiee(m_session);
}
