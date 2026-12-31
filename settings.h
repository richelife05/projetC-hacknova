#ifndef SETTINGS_H
#define SETTINGS_H

/*
 * HACKNOVA - Paramètres, Profil utilisateur, Conditions d'utilisation et Aide.
 *
 * Les préférences d'interface sont enregistrées avec QSettings (thème, tableau de
 * bord, notifications, verrouillage...). Les données métier restent dans Oracle.
 * Le changement de mot de passe utilise la classe Employe de Lina
 * (Employe::authentifier / verifierSaisie / modifier) sans modifier ses règles.
 */

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QImage>
#include <QPixmap>
#include <QString>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;
class QVBoxLayout;

struct Session
{
    QString id, nom, prenom, role, statut, email, salle;
    QString source;              // "EMPLOYE" (module de Lina) ou "UTILISATEURS" (module de Rayen)
    QDateTime debut;
    bool valide() const { return !id.isEmpty(); }
    QString nomComplet() const { return (prenom + " " + nom).trimmed().isEmpty() ? id : (prenom + " " + nom).trimmed(); }
    QString initiales() const;
};

namespace Conditions {
constexpr int VERSION = 1;
QString texteHtml();
// Affiche les conditions ; si exigerAcceptation, renvoie true seulement si l'utilisateur accepte
bool afficher(QWidget *parent, bool exigerAcceptation);
void enregistrerAcceptation(const QString &idUtilisateur);
QDateTime dateAcceptation(const QString &idUtilisateur);   // invalide si jamais acceptée (version courante)
}

namespace Aide {
void afficher(QWidget *parent);
}

// Avatar rond (dégradé HACKNOVA + initiales)
QPixmap avatarInitiales(const QString &initiales, int taille);

// Changement du mot de passe d'un employé (règles de Lina) ; renvoie true si effectué
bool changerMotDePasse(QWidget *parent, const Session &session);

class Parametres : public QWidget
{
    Q_OBJECT
public:
    explicit Parametres(QWidget *parent = nullptr);
    void definirSession(const Session &s);

signals:
    void preferencesChangees();
    void deconnexionDemandee();

private:
    QWidget *section(const QString &icone, const QString &titre, const QString &description, QVBoxLayout **contenu);
    QCheckBox *caseCochee(const QString &texte, const QString &cle, bool defaut, QVBoxLayout *l);
    void majSession();
    void majBase();

    Session m_session;
    QComboBox *m_comboTheme = nullptr;
    QLabel *m_lblSession = nullptr;
    QLabel *m_lblBase = nullptr;
};

// Données complémentaires du profil (table Oracle PROFIL_UTILISATEUR)
struct DonneesProfil
{
    QString telephone, adresse, ville, poste, departement, competences, langues, linkedin, github, bio;
    QDate naissance;
    QByteArray photo;            // image JPEG/PNG (colonne BLOB PHOTO)
    QDateTime miseAJour;
    bool existe = false;
};

namespace ProfilBase {
DonneesProfil charger(const QString &idCompte);
bool enregistrer(const Session &s, const DonneesProfil &d, QString *erreur);
bool enregistrerPhoto(const Session &s, const QByteArray &photo, QString *erreur);   // photo vide = suppression
}

// Avatar du compte : photo Oracle si elle existe, sinon initiales
QPixmap photoCompte(const Session &s, int taille, bool rechargerDepuisBase = false);
QPixmap imageRonde(const QImage &image, int taille);

class QDateEdit;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

class Profil : public QWidget
{
    Q_OBJECT
public:
    explicit Profil(QWidget *parent = nullptr);
    void definirSession(const Session &s);

signals:
    void deconnexionDemandee();
    void ouvrirParametres();
    void sessionModifiee(const Session &s);     // nom, prénom, e-mail ou photo modifiés

private:
    void reconstruire();
    void marquerModifie();
    void majCompletion();
    void enregistrer();
    void choisirPhoto();
    void retirerPhoto();
    QLineEdit *champ(const QString &valeur, const QString &placeholder, int max, bool lectureSeule = false);

    Session m_session;
    DonneesProfil m_donnees;
    QVBoxLayout *m_contenu = nullptr;
    bool m_modifie = false;

    QLabel *m_avatar = nullptr, *m_lblCompletion = nullptr, *m_lblErreur = nullptr, *m_lblMaj = nullptr;
    QLabel *m_lblCompteurBio = nullptr;
    QWidget *m_tags = nullptr;
    QProgressBar *m_barreCompletion = nullptr;
    QPushButton *m_btnEnregistrer = nullptr, *m_btnAnnuler = nullptr, *m_btnRetirerPhoto = nullptr;
    QLineEdit *m_nom = nullptr, *m_prenom = nullptr, *m_email = nullptr, *m_tel = nullptr, *m_adresse = nullptr,
              *m_ville = nullptr, *m_poste = nullptr, *m_departement = nullptr, *m_competences = nullptr,
              *m_langues = nullptr, *m_linkedin = nullptr, *m_github = nullptr;
    QDateEdit *m_naissance = nullptr;
    QPlainTextEdit *m_bio = nullptr;
};

#endif // SETTINGS_H
