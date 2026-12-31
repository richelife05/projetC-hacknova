#include "recuperation.h"
#include "apparence.h"
#include "connection.h"
#include "son.h"

#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSqlError>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

// employe.cpp (module de Lina) : envoi Gmail SMTP/SSL du code de vérification
bool hnEnvoyerCodeVerification(const QString &email, const QString &code, QString *erreur);

namespace {

QLabel *texte(const QString &t, int px, int poids, const QColor &c, bool centre = false)
{
    auto *l = new QLabel(t); l->setWordWrap(true); l->setTextFormat(Qt::RichText);
    l->setStyleSheet(QString("color:%1;font-size:%2px;font-weight:%3;background:transparent;").arg(c.name()).arg(px).arg(poids));
    if (centre) l->setAlignment(Qt::AlignCenter);
    return l;
}

QLabel *erreurVide()
{
    auto *l = new QLabel; l->setWordWrap(true); l->hide();
    l->setStyleSheet("color:#FB7185;background:rgba(244,63,94,0.10);border:1px solid rgba(244,63,94,0.35);"
                     "border-radius:10px;padding:8px 12px;font-size:12px;font-weight:600;");
    return l;
}

QPushButton *bouton(const QString &t, const char *role)
{
    auto *b = new QPushButton(t); b->setProperty("hn", role); b->setMinimumHeight(44); b->setCursor(Qt::PointingHandCursor);
    return b;
}

QString masquer(const QString &email)
{
    const int at = email.indexOf('@');
    if (at <= 1) return email;
    const QString local = email.left(at);
    return local.left(2) + QString(qMax(2, local.size() - 3), QChar(0x2022)) + local.right(1) + email.mid(at);
}

// Champ d'un chiffre : retour arrière et flèches pour passer d'une case à l'autre
class Chiffre : public QLineEdit
{
public:
    QList<QLineEdit *> *cases = nullptr;
    int index = 0;
protected:
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Backspace && text().isEmpty() && index > 0) {
            (*cases)[index - 1]->clear(); (*cases)[index - 1]->setFocus(); return;
        }
        if (e->key() == Qt::Key_Left && index > 0) { (*cases)[index - 1]->setFocus(); return; }
        if (e->key() == Qt::Key_Right && index < cases->size() - 1) { (*cases)[index + 1]->setFocus(); return; }
        QLineEdit::keyPressEvent(e);
    }
};

} // namespace

// ---------------------------------------------------------------------------
AssistantRecuperation::AssistantRecuperation(QWidget *parent, const QString &suggestion)
    : HnUi::CarteModale(parent)
{
    setFixedWidth(600);
    const auto &p = Apparence::palette();

    // En-tête : titre + étapes
    auto *haut = new QHBoxLayout; haut->setSpacing(12);
    auto *logo = new QLabel; logo->setPixmap(HnUi::pastille("cle", Apparence::teinte(QColor("#6366F1")), QColor("#22D3EE"), 46));
    auto *col = new QVBoxLayout; col->setSpacing(0);
    col->addWidget(texte("Récupération du mot de passe", 17, 800, p.texte));
    col->addWidget(texte("Compte employé HACKNOVA · sécurisé par code e-mail", 11, 600, p.texteFaible));
    auto *fermer = new QPushButton("✕"); fermer->setFixedSize(34, 34); fermer->setCursor(Qt::PointingHandCursor);
    fermer->setToolTip("Fermer");
    fermer->setStyleSheet(QString("QPushButton{background:transparent;color:%1;border:1px solid %2;border-radius:17px;font-size:13px}"
                                  "QPushButton:hover{color:#FB7185;border-color:#FB7185}").arg(p.texteDoux.name(), p.bordure.name()));
    connect(fermer, &QPushButton::clicked, this, &QDialog::reject);
    haut->addWidget(logo); haut->addLayout(col, 1); haut->addWidget(fermer, 0, Qt::AlignTop);
    contenu()->addLayout(haut);

    auto *etapes = new QHBoxLayout; etapes->setSpacing(6);
    const QStringList noms = {"E-mail", "Code", "Mot de passe", "Terminé"};
    for (int i = 0; i < noms.size(); ++i) {
        auto *pt = new QLabel(QString("%1  %2").arg(i + 1).arg(noms[i])); pt->setAlignment(Qt::AlignCenter);
        pt->setMinimumHeight(30);
        m_points << pt;
        etapes->addWidget(pt, 1);
    }
    contenu()->addSpacing(4);
    contenu()->addLayout(etapes);
    contenu()->addSpacing(8);

    m_pile = new QStackedWidget;
    m_pile->addWidget(pageEmail());       // 0
    m_pile->addWidget(pageEnvoi());       // 1
    m_pile->addWidget(pageCode());        // 2
    m_pile->addWidget(pageMotDePasse());  // 3
    m_pile->addWidget(pageSucces());      // 4
    contenu()->addWidget(m_pile);

    m_timer = new QTimer(this); m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &AssistantRecuperation::majCompteur);

    if (suggestion.contains('@')) m_editEmail->setText(suggestion.trimmed());
    allerA(0);
}

void AssistantRecuperation::allerA(int index)
{
    const auto &p = Apparence::palette();
    m_pile->setCurrentIndex(index);
    const int etape = index <= 1 ? 0 : index - 1;
    for (int i = 0; i < m_points.size(); ++i) {
        QString css;
        if (i < etape) css = QString("background:rgba(16,185,129,0.14);color:%1;border:1px solid rgba(16,185,129,0.45);").arg(p.succes.name());
        else if (i == etape) css = QString("background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %1,stop:1 #06B6D4);color:#FFFFFF;border:none;")
                                     .arg(Apparence::teinte(QColor("#4F46E5")).name());
        else css = QString("background:%1;color:%2;border:1px solid %3;").arg(p.carteAlt.name(), p.texteFaible.name(), p.bordure.name());
        m_points[i]->setStyleSheet(css + "border-radius:15px;font-size:11px;font-weight:800;padding:0 8px;");
        m_points[i]->setText((i < etape ? QString("✓  ") : QString("%1  ").arg(i + 1)) + QStringList{"E-mail", "Code", "Mot de passe", "Terminé"}[i]);
    }
    adjustSize();
    if (index == 0) m_editEmail->setFocus();
    if (index == 2 && !m_chiffres.isEmpty()) m_chiffres.first()->setFocus();
    if (index == 3) m_editMdp->setFocus();
}

void AssistantRecuperation::erreur(QLabel *l, const QString &t)
{
    l->setText(t); l->setVisible(!t.isEmpty());
    if (!t.isEmpty()) { Son::jouer(Son::Alerte); secouer(); }
    adjustSize();
}

// ---------------------------------------------------------------------------
// Étape 1 : e-mail
// ---------------------------------------------------------------------------
QWidget *AssistantRecuperation::pageEmail()
{
    const auto &p = Apparence::palette();
    auto *w = new QWidget; auto *v = new QVBoxLayout(w); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(10);
    v->addWidget(texte("Mot de passe oublié ?", 24, 900, p.texte));
    v->addWidget(texte("Saisissez l'adresse e-mail associée à votre compte. Nous vous enverrons un "
                       "<b>code de vérification à 6 chiffres</b> pour choisir un nouveau mot de passe.", 13, 400, p.texteDoux));
    v->addSpacing(6);
    v->addWidget(texte("ADRESSE E-MAIL", 11, 800, p.texteFaible));
    m_editEmail = new QLineEdit; m_editEmail->setProperty("hn", "champ"); m_editEmail->setMinimumHeight(46);
    m_editEmail->setPlaceholderText("prenom.nom@exemple.com");
    m_editEmail->addAction(Apparence::icone("mail", p.texteFaible, 18), QLineEdit::LeadingPosition);
    v->addWidget(m_editEmail);
    m_errEmail = erreurVide(); v->addWidget(m_errEmail);
    auto *note = texte("Le code expire après 5 minutes · 5 essais maximum · votre mot de passe actuel reste valable "
                       "tant que vous n'en avez pas choisi un nouveau.", 11, 500, p.texteFaible);
    v->addWidget(note);
    v->addSpacing(8);
    auto *rang = new QHBoxLayout; rang->setSpacing(10);
    auto *annuler = bouton("Retour à la connexion", "secondaire");
    m_btnContinuer = bouton("Continuer", "primaire");
    rang->addWidget(annuler, 1); rang->addWidget(m_btnContinuer, 1);
    v->addLayout(rang);
    connect(annuler, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_btnContinuer, &QPushButton::clicked, this, &AssistantRecuperation::validerEmail);
    connect(m_editEmail, &QLineEdit::returnPressed, this, &AssistantRecuperation::validerEmail);
    connect(m_editEmail, &QLineEdit::textChanged, this, [this]() { m_errEmail->hide(); });
    return w;
}

void AssistantRecuperation::validerEmail()
{
    const QString email = m_editEmail->text().trimmed();
    static const QRegularExpression re("^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}$");
    if (!re.match(email).hasMatch()) { erreur(m_errEmail, "Adresse e-mail invalide. Exemple : prenom.nom@exemple.com"); return; }

    QSqlQuery q;
    q.prepare("SELECT IDEMPLOYE, NOM, PRENOM, EMAIL, STATUT FROM EMPLOYE WHERE UPPER(TRIM(EMAIL)) = UPPER(:e)");
    q.bindValue(":e", email);
    if (!q.exec()) { erreur(m_errEmail, "Base de données indisponible : " + q.lastError().text()); return; }
    if (!q.next()) {
        erreur(m_errEmail, "Aucun compte employé n'est associé à cette adresse. Vérifiez l'orthographe "
                           "ou demandez à un Administrateur de renseigner votre e-mail.");
        return;
    }
    const QString statut = q.value(4).toString().trimmed();
    if (statut.compare("Inactif", Qt::CaseInsensitive) == 0) {
        erreur(m_errEmail, "Ce compte est inactif : contactez un Administrateur HACKNOVA.");
        return;
    }
    m_id = q.value(0).toString().trimmed();
    m_nom = (q.value(2).toString().trimmed() + " " + q.value(1).toString().trimmed()).trimmed();
    m_email = q.value(3).toString().trimmed();

    const bool oui = HnUi::confirmer(this, "mail", "Êtes-vous sûr ?",
        QString("Un code de vérification va être envoyé au compte <b>%1</b> (%2)<br>à l'adresse <b>%3</b>.<br><br>"
                "Voulez-vous vraiment réinitialiser le mot de passe de ce compte ?")
            .arg(m_nom.toHtmlEscaped(), m_id.toHtmlEscaped(), masquer(m_email).toHtmlEscaped()),
        "Oui, envoyer le code", "Non, annuler");
    if (!oui) return;
    envoyerCode();
}

// ---------------------------------------------------------------------------
// Envoi du code (thread de travail : l'interface reste animée)
// ---------------------------------------------------------------------------
QWidget *AssistantRecuperation::pageEnvoi()
{
    const auto &p = Apparence::palette();
    auto *w = new QWidget; auto *v = new QVBoxLayout(w); v->setContentsMargins(0, 10, 0, 0); v->setSpacing(10);
    auto *sp = new HnUi::Spinner(w, 62);
    auto *r = new QHBoxLayout; r->addStretch(); r->addWidget(sp); r->addStretch();
    v->addLayout(r);
    m_lblEnvoi = texte("Envoi du code en cours…", 18, 800, p.texte, true);
    m_lblEnvoiDetail = texte("", 12, 500, p.texteDoux, true);
    v->addWidget(m_lblEnvoi); v->addWidget(m_lblEnvoiDetail);

    m_zoneEchec = new QWidget; auto *z = new QVBoxLayout(m_zoneEchec); z->setContentsMargins(0, 6, 0, 0); z->setSpacing(10);
    auto *rang = new QHBoxLayout; rang->setSpacing(10);
    auto *retour = bouton("Retour", "secondaire");
    auto *config = bouton("Configurer l'envoi Gmail", "secondaire");
    auto *reessayer = bouton("Réessayer", "primaire");
    rang->addWidget(retour, 1); rang->addWidget(config, 1); rang->addWidget(reessayer, 1);
    z->addLayout(rang);
    v->addWidget(m_zoneEchec);
    m_zoneEchec->hide();
    connect(retour, &QPushButton::clicked, this, [this]() { allerA(0); });
    connect(reessayer, &QPushButton::clicked, this, &AssistantRecuperation::envoyerCode);
    connect(config, &QPushButton::clicked, this, [this]() { if (configurerEnvoi(this)) envoyerCode(); });
    return w;
}

void AssistantRecuperation::envoyerCode()
{
    if (m_dernierEnvoi.isValid() && m_dernierEnvoi.secsTo(QDateTime::currentDateTime()) < 60 && m_pile->currentIndex() == 2) {
        erreur(m_errCode, QString("Patientez encore %1 s avant de demander un nouveau code.")
                              .arg(60 - m_dernierEnvoi.secsTo(QDateTime::currentDateTime())));
        return;
    }
    m_code = QString("%1").arg(QRandomGenerator::global()->bounded(100000, 1000000));
    m_lblEnvoi->setText("Envoi du code en cours…");
    m_lblEnvoiDetail->setText("Connexion sécurisée à Gmail (SSL) · destinataire " + masquer(m_email).toHtmlEscaped());
    m_zoneEchec->hide();
    allerA(1);

    const QString email = m_email, code = m_code;
    auto *resultat = new QPair<bool, QString>(false, QString());
    QThread *t = QThread::create([email, code, resultat]() {
        QString err;
        resultat->first = hnEnvoyerCodeVerification(email, code, &err);
        resultat->second = err;
    });
    QPointer<AssistantRecuperation> moi(this);
    connect(t, &QThread::finished, t, &QObject::deleteLater);
    connect(t, &QThread::finished, this, [moi, resultat]() {
        const bool ok = resultat->first; const QString err = resultat->second; delete resultat;
        if (!moi) return;
        const auto &p = Apparence::palette();
        const bool nonConfigure = err.contains("non configur", Qt::CaseInsensitive);
        moi->m_dernierEnvoi = QDateTime::currentDateTime();
        if (ok || (nonConfigure && Connection::createInstance().modeDemo())) {
            moi->m_expiration = QDateTime::currentDateTime().addSecs(300);
            moi->m_essais = 0;
            for (auto *c : std::as_const(moi->m_chiffres)) c->clear();
            moi->m_errCode->hide();
            moi->m_lblCodeInfo->setText(QString("Saisissez le code à 6 chiffres envoyé à <b>%1</b>.").arg(masquer(moi->m_email).toHtmlEscaped()));
            if (ok) {
                moi->m_bandeauDemo->hide();
            } else {
                moi->m_lblCodeInfo->setText("Aucun compte Gmail d'envoi n'est configuré sur ce poste : l'e-mail n'a pas été envoyé.");
                moi->m_bandeauDemo->setText(QString("<b>MODE DÉMO</b> · Code de vérification : <span style='font-size:20px;letter-spacing:6px;color:%1'><b>%2</b></span>"
                                                    "<br><span style='font-size:11px'>En production, ce code arrive uniquement par e-mail "
                                                    "(Paramètres du Centre HACKNOVA › E-mail d'envoi).</span>").arg(p.alerte.name(), moi->m_code));
                moi->m_bandeauDemo->show();
                moi->setProperty("hn_code_demo", moi->m_code);   // mode démo uniquement (captures automatiques)
            }
            moi->m_timer->start(); moi->majCompteur();
            Son::jouer(Son::Succes);
            moi->allerA(2);
        } else {
            moi->m_lblEnvoi->setText(nonConfigure ? "L'envoi d'e-mails n'est pas encore configuré" : "Le code n'a pas pu être envoyé");
            QString detail = nonConfigure
                ? "Pour recevoir le code, HACKNOVA a besoin d'une adresse Gmail d'envoi et de son <b>mot de passe d'application</b> "
                  "(16 lettres, créé sur myaccount.google.com/apppasswords). Cliquez sur « Configurer l'envoi Gmail »."
                : err.toHtmlEscaped().replace("\n", "<br>");
            moi->m_lblEnvoiDetail->setText(detail);
            moi->m_zoneEchec->show();
            Son::jouer(Son::Alerte);
            moi->adjustSize();
        }
    });
    t->start();
}

// ---------------------------------------------------------------------------
// Étape 2 : code
// ---------------------------------------------------------------------------
QWidget *AssistantRecuperation::pageCode()
{
    const auto &p = Apparence::palette();
    auto *w = new QWidget; auto *v = new QVBoxLayout(w); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(10);
    v->addWidget(texte("Vérifiez votre boîte mail", 24, 900, p.texte));
    m_lblCodeInfo = texte("", 13, 400, p.texteDoux); v->addWidget(m_lblCodeInfo);
    m_bandeauDemo = new QLabel; m_bandeauDemo->setWordWrap(true); m_bandeauDemo->setAlignment(Qt::AlignCenter);
    m_bandeauDemo->setStyleSheet(QString("color:%1;background:rgba(245,158,11,0.12);border:1px dashed rgba(245,158,11,0.6);"
                                         "border-radius:12px;padding:10px 12px;font-size:12px;").arg(Apparence::estSombre() ? "#FCD34D" : "#92400E"));
    m_bandeauDemo->hide(); v->addWidget(m_bandeauDemo);
    v->addSpacing(6);
    auto *rang = new QHBoxLayout; rang->setSpacing(10); rang->addStretch();
    for (int i = 0; i < 6; ++i) {
        auto *c = new Chiffre; c->cases = &m_chiffres; c->index = i;
        c->setMaxLength(1); c->setFixedSize(58, 66); c->setAlignment(Qt::AlignCenter);
        c->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]"), c));
        c->setStyleSheet(QString("QLineEdit{background:%1;color:%2;border:2px solid %3;border-radius:14px;font-size:28px;font-weight:900}"
                                 "QLineEdit:focus{border:2px solid %4;background:%5}")
                             .arg(p.carteAlt.name(), p.texte.name(), p.bordure.name(), p.accent.name(), p.carte.name()));
        m_chiffres << c;
        rang->addWidget(c);
        if (i == 2) rang->addSpacing(8);
        connect(c, &QLineEdit::textEdited, this, [this, i](const QString &t) {
            if (!t.isEmpty() && i < 5) m_chiffres[i + 1]->setFocus();
            m_errCode->hide();
            QString tout; for (auto *x : std::as_const(m_chiffres)) tout += x->text();
            if (tout.size() == 6) verifierCode();
        });
    }
    rang->addStretch();
    v->addLayout(rang);
    m_lblCompteur = texte("", 12, 700, p.texteFaible, true); v->addWidget(m_lblCompteur);
    m_errCode = erreurVide(); v->addWidget(m_errCode);
    v->addSpacing(6);
    auto *bas = new QHBoxLayout; bas->setSpacing(10);
    auto *retour = bouton("Changer d'adresse", "secondaire");
    m_btnRenvoyer = bouton("Renvoyer le code", "secondaire");
    m_btnVerifier = bouton("Vérifier", "primaire");
    bas->addWidget(retour, 1); bas->addWidget(m_btnRenvoyer, 1); bas->addWidget(m_btnVerifier, 1);
    v->addLayout(bas);
    connect(retour, &QPushButton::clicked, this, [this]() { m_timer->stop(); allerA(0); });
    connect(m_btnRenvoyer, &QPushButton::clicked, this, &AssistantRecuperation::envoyerCode);
    connect(m_btnVerifier, &QPushButton::clicked, this, &AssistantRecuperation::verifierCode);
    return w;
}

void AssistantRecuperation::majCompteur()
{
    const auto &p = Apparence::palette();
    const qint64 reste = QDateTime::currentDateTime().secsTo(m_expiration);
    const qint64 attente = m_dernierEnvoi.isValid() ? 60 - m_dernierEnvoi.secsTo(QDateTime::currentDateTime()) : 0;
    m_btnRenvoyer->setEnabled(attente <= 0);
    m_btnRenvoyer->setText(attente > 0 ? QString("Renvoyer (%1 s)").arg(attente) : QString("Renvoyer le code"));
    if (reste <= 0) {
        m_lblCompteur->setText(QString("<span style='color:%1'>Code expiré : demandez un nouveau code.</span>").arg(p.danger.name()));
        m_btnVerifier->setEnabled(false);
        return;
    }
    m_btnVerifier->setEnabled(true);
    m_lblCompteur->setText(QString("Le code expire dans <b style='color:%1'>%2:%3</b> · essais restants : <b>%4</b>")
                               .arg(reste <= 60 ? p.danger.name() : p.accent.name())
                               .arg(reste / 60).arg(reste % 60, 2, 10, QChar('0')).arg(5 - m_essais));
}

void AssistantRecuperation::verifierCode()
{
    QString saisi; for (auto *x : std::as_const(m_chiffres)) saisi += x->text();
    if (saisi.size() != 6) { erreur(m_errCode, "Saisissez les 6 chiffres du code."); return; }
    if (QDateTime::currentDateTime() > m_expiration) { erreur(m_errCode, "Ce code a expiré. Cliquez sur « Renvoyer le code »."); return; }
    if (saisi != m_code) {
        ++m_essais;
        for (auto *x : std::as_const(m_chiffres)) x->clear();
        m_chiffres.first()->setFocus();
        if (m_essais >= 5) {
            m_code.clear(); m_expiration = QDateTime::currentDateTime();
            erreur(m_errCode, "Trop d'essais incorrects : ce code est annulé. Demandez un nouveau code.");
        } else {
            erreur(m_errCode, QString("Code incorrect. Il vous reste %1 essai(s).").arg(5 - m_essais));
        }
        majCompteur();
        return;
    }
    m_timer->stop();
    Son::jouer(Son::Succes);
    allerA(3);
}

// ---------------------------------------------------------------------------
// Étape 3 : nouveau mot de passe
// ---------------------------------------------------------------------------
QWidget *AssistantRecuperation::pageMotDePasse()
{
    const auto &p = Apparence::palette();
    auto *w = new QWidget; auto *v = new QVBoxLayout(w); v->setContentsMargins(0, 0, 0, 0); v->setSpacing(10);
    v->addWidget(texte("Nouveau mot de passe", 24, 900, p.texte));
    v->addWidget(texte("Code vérifié. Choisissez un mot de passe que vous n'utilisez nulle part ailleurs.", 13, 400, p.texteDoux));
    auto champ = [&](const QString &ph) {
        auto *e = new QLineEdit; e->setProperty("hn", "champ"); e->setMinimumHeight(46); e->setMaxLength(50);
        e->setEchoMode(QLineEdit::Password); e->setPlaceholderText(ph);
        auto *oeil = e->addAction(Apparence::icone("oeil", p.texteFaible, 18), QLineEdit::TrailingPosition);
        connect(oeil, &QAction::triggered, e, [e]() { e->setEchoMode(e->echoMode() == QLineEdit::Password ? QLineEdit::Normal : QLineEdit::Password); });
        return e;
    };
    v->addWidget(texte("NOUVEAU MOT DE PASSE", 11, 800, p.texteFaible));
    m_editMdp = champ("8 caractères minimum"); v->addWidget(m_editMdp);
    auto *fl = new QHBoxLayout; fl->setSpacing(10);
    m_force = new QProgressBar; m_force->setRange(0, 4); m_force->setTextVisible(false); m_force->setFixedHeight(8);
    m_lblForce = texte("", 11, 800, p.texteFaible); m_lblForce->setFixedWidth(90);
    fl->addWidget(m_force, 1); fl->addWidget(m_lblForce);
    v->addLayout(fl);
    m_regles = texte("", 11, 600, p.texteFaible); v->addWidget(m_regles);
    v->addWidget(texte("CONFIRMER LE MOT DE PASSE", 11, 800, p.texteFaible));
    m_editMdp2 = champ("Saisissez-le une seconde fois"); v->addWidget(m_editMdp2);
    m_errMdp = erreurVide(); v->addWidget(m_errMdp);
    v->addSpacing(6);
    m_btnEnregistrer = bouton("Enregistrer le nouveau mot de passe", "primaire");
    v->addWidget(m_btnEnregistrer);
    connect(m_editMdp, &QLineEdit::textChanged, this, &AssistantRecuperation::majForce);
    connect(m_editMdp2, &QLineEdit::textChanged, this, &AssistantRecuperation::majForce);
    connect(m_editMdp2, &QLineEdit::returnPressed, this, &AssistantRecuperation::enregistrer);
    connect(m_btnEnregistrer, &QPushButton::clicked, this, &AssistantRecuperation::enregistrer);
    majForce();
    return w;
}

void AssistantRecuperation::majForce()
{
    const auto &p = Apparence::palette();
    const QString m = m_editMdp->text();
    const bool longueur = m.size() >= 8, maj = m.contains(QRegularExpression("[A-Z]")),
               chiffre = m.contains(QRegularExpression("[0-9]")), special = m.contains(QRegularExpression("[^A-Za-z0-9]"));
    const int score = m.isEmpty() ? 0 : int(longueur) + int(maj) + int(chiffre) + int(special);
    const QStringList noms = {"", "Faible", "Moyen", "Bon", "Excellent"};
    const QList<QColor> couleurs = {p.bordure, p.danger, p.alerte, p.info, p.succes};
    m_force->setValue(score);
    m_force->setStyleSheet(QString("QProgressBar{background:%1;border:none;border-radius:4px}QProgressBar::chunk{background:%2;border-radius:4px}")
                               .arg(p.carteAlt.name(), couleurs[score].name()));
    m_lblForce->setText(QString("<span style='color:%1'>%2</span>").arg(couleurs[score].name(), noms[score]));
    auto r = [&](bool ok, const QString &t) {
        return QString("<span style='color:%1'>%2 %3</span>").arg(ok ? p.succes.name() : p.texteFaible.name(), ok ? "✓" : "•", t);
    };
    m_regles->setText(r(longueur, "8 caractères") + "&nbsp;&nbsp;&nbsp;" + r(maj, "une majuscule") + "&nbsp;&nbsp;&nbsp;"
                      + r(chiffre, "un chiffre") + "&nbsp;&nbsp;&nbsp;" + r(special, "un symbole")
                      + "&nbsp;&nbsp;&nbsp;" + r(!m.isEmpty() && m == m_editMdp2->text(), "identiques"));
    m_errMdp->hide();
}

void AssistantRecuperation::enregistrer()
{
    const QString m = m_editMdp->text();
    if (m.size() < 8 || m.size() > 50) { erreur(m_errMdp, "Le mot de passe doit contenir entre 8 et 50 caractères."); return; }
    if (m != m_editMdp2->text()) { erreur(m_errMdp, "Les deux mots de passe ne correspondent pas."); return; }
    if (m_code.isEmpty()) { erreur(m_errMdp, "Session de récupération expirée : recommencez."); return; }
    QSqlQuery q;
    q.prepare("UPDATE EMPLOYE SET MDP = :mdp WHERE UPPER(TRIM(IDEMPLOYE)) = UPPER(:id)");
    q.bindValue(":mdp", m);
    q.bindValue(":id", m_id);
    if (!q.exec() || q.numRowsAffected() == 0) {
        erreur(m_errMdp, "Mise à jour impossible : " + q.lastError().text());
        return;
    }
    m_code.clear();   // code à usage unique
    m_lblSucces->setText(QString("Le mot de passe du compte <b>%1</b> (%2) a été modifié.<br>"
                                 "Vous pouvez maintenant vous connecter avec votre nouveau mot de passe.")
                             .arg(m_nom.toHtmlEscaped(), m_id.toHtmlEscaped()));
    Son::jouer(Son::Succes);
    allerA(4);
}

// ---------------------------------------------------------------------------
// Étape 4 : succès
// ---------------------------------------------------------------------------
QWidget *AssistantRecuperation::pageSucces()
{
    const auto &p = Apparence::palette();
    auto *w = new QWidget; auto *v = new QVBoxLayout(w); v->setContentsMargins(0, 6, 0, 0); v->setSpacing(12);
    auto *ic = new QLabel; ic->setAlignment(Qt::AlignCenter);
    ic->setPixmap(HnUi::pastille("check", QColor("#10B981"), QColor("#22D3EE"), 96));
    v->addWidget(ic);
    v->addWidget(texte("Mot de passe mis à jour", 24, 900, p.texte, true));
    m_lblSucces = texte("", 13, 400, p.texteDoux, true); v->addWidget(m_lblSucces);
    v->addSpacing(8);
    auto *b = bouton("Se connecter", "primaire");
    v->addWidget(b);
    connect(b, &QPushButton::clicked, this, &QDialog::accept);
    return w;
}

// ---------------------------------------------------------------------------
// Configuration Gmail : fichier hacknova_mail.ini dans le dossier de données de l'application
// ---------------------------------------------------------------------------
bool AssistantRecuperation::configurerEnvoi(QWidget *parent)
{
    const auto &p = Apparence::palette();
    HnUi::CarteModale d(parent);
    d.setFixedWidth(620);
    auto *haut = new QHBoxLayout; haut->setSpacing(12);
    auto *ic = new QLabel; ic->setPixmap(HnUi::pastille("mail", Apparence::teinte(QColor("#6366F1")), QColor("#22D3EE"), 52));
    auto *col = new QVBoxLayout; col->setSpacing(0);
    col->addWidget(texte("E-mail d'envoi des codes", 19, 800, p.texte));
    col->addWidget(texte("Compte Gmail qui envoie les codes « Mot de passe oublié »", 12, 500, p.texteFaible));
    haut->addWidget(ic); haut->addLayout(col, 1);
    d.contenu()->addLayout(haut);

    auto *aide = texte(
        "<b>Comment obtenir le mot de passe d'application (2 minutes) :</b><br>"
        "1. Connectez-vous au compte Gmail qui enverra les codes.<br>"
        "2. Activez la <b>Validation en deux étapes</b> (Compte Google › Sécurité).<br>"
        "3. Ouvrez <b>myaccount.google.com/apppasswords</b>, nommez l'application « HACKNOVA » et cliquez sur Créer.<br>"
        "4. Copiez les <b>16 lettres</b> affichées et collez-les ci-dessous (les espaces sont ignorés).", 12, 400, p.texteDoux);
    aide->setStyleSheet(aide->styleSheet() + QString("background:%1;border:1px solid %2;border-radius:12px;padding:12px 14px;")
                                                .arg(p.carteAlt.name(), p.bordure.name()));
    d.contenu()->addWidget(aide);
    auto *lienGoogle = new QPushButton("Ouvrir la page Google des mots de passe d'application");
    lienGoogle->setProperty("hn", "lien"); lienGoogle->setCursor(Qt::PointingHandCursor);
    QObject::connect(lienGoogle, &QPushButton::clicked, []() { QDesktopServices::openUrl(QUrl("https://myaccount.google.com/apppasswords")); });
    d.contenu()->addWidget(lienGoogle);

    // valeurs existantes
    const QString dossier = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString chemin = dossier + "/hacknova_mail.ini";
    QString adresse;
    { QFile f(chemin); if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        for (const QString &l : QString::fromUtf8(f.readAll()).split('\n'))
            if (l.trimmed().startsWith("address=")) adresse = l.trimmed().mid(8).trimmed();
    } }
    d.contenu()->addWidget(texte("ADRESSE GMAIL D'ENVOI", 11, 800, p.texteFaible));
    auto *eA = new QLineEdit(adresse); eA->setProperty("hn", "champ"); eA->setMinimumHeight(44);
    eA->setPlaceholderText("votre.compte@gmail.com");
    d.contenu()->addWidget(eA);
    d.contenu()->addWidget(texte("MOT DE PASSE D'APPLICATION (16 LETTRES)", 11, 800, p.texteFaible));
    auto *eM = new QLineEdit; eM->setProperty("hn", "champ"); eM->setMinimumHeight(44);
    eM->setEchoMode(QLineEdit::Password); eM->setPlaceholderText(adresse.isEmpty() ? "abcd efgh ijkl mnop" : "Laisser vide pour conserver l'actuel");
    d.contenu()->addWidget(eM);
    auto *etat = texte("", 12, 600, p.texteDoux); etat->hide();
    d.contenu()->addWidget(etat);
    d.contenu()->addSpacing(6);
    auto *rang = new QHBoxLayout; rang->setSpacing(10);
    auto *annuler = bouton("Annuler", "secondaire");
    auto *tester = bouton("Enregistrer et tester", "secondaire");
    auto *ok = bouton("Enregistrer", "primaire");
    rang->addWidget(annuler, 1); rang->addWidget(tester, 1); rang->addWidget(ok, 1);
    d.contenu()->addLayout(rang);

    auto ecrire = [&]() -> bool {
        QString mdp; for (const QChar c : eM->text()) if (c.unicode() < 128 && c.isLetterOrNumber()) mdp += c;
        QString ancienMdp;
        { QFile f(chemin); if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            for (const QString &l : QString::fromUtf8(f.readAll()).split('\n'))
                if (l.trimmed().startsWith("app_password=")) ancienMdp = l.trimmed().mid(13).trimmed(); }
        if (mdp.isEmpty()) mdp = ancienMdp;
        static const QRegularExpression re("^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}$");
        if (!re.match(eA->text().trimmed()).hasMatch()) { etat->setText("<span style='color:#FB7185'>Adresse Gmail invalide.</span>"); etat->show(); d.secouer(); return false; }
        if (mdp.size() != 16) { etat->setText("<span style='color:#FB7185'>Le mot de passe d'application Google contient 16 lettres.</span>"); etat->show(); d.secouer(); return false; }
        QDir().mkpath(dossier);
        QFile f(chemin);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) { etat->setText("<span style='color:#FB7185'>Écriture impossible : " + chemin.toHtmlEscaped() + "</span>"); etat->show(); return false; }
        QTextStream s(&f);
        s << "; HACKNOVA - compte Gmail d'envoi des codes de verification\n"
          << "address=" << eA->text().trimmed() << "\n"
          << "app_password=" << mdp << "\n";
        return true;
    };
    bool enregistre = false;
    QObject::connect(annuler, &QPushButton::clicked, &d, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &d, [&]() { if (ecrire()) { enregistre = true; d.accept(); } });
    QObject::connect(tester, &QPushButton::clicked, &d, [&]() {
        if (!ecrire()) return;
        enregistre = true;
        etat->setText("Envoi d'un code de test à " + eA->text().trimmed().toHtmlEscaped() + "…"); etat->show();
        QApplication::setOverrideCursor(Qt::WaitCursor); QApplication::processEvents();
        QString err;
        const bool r = hnEnvoyerCodeVerification(eA->text().trimmed(), "123456", &err);
        QApplication::restoreOverrideCursor();
        if (r) { etat->setText(QString("<span style='color:%1'>✓ E-mail de test envoyé : vérifiez la boîte de réception (et les spams).</span>").arg(p.succes.name())); Son::jouer(Son::Succes); }
        else { etat->setText("<span style='color:#FB7185'>Échec : " + err.left(400).toHtmlEscaped() + "</span>"); Son::jouer(Son::Alerte); d.secouer(); }
        d.adjustSize();
    });
    d.exec();
    return enregistre;
}
