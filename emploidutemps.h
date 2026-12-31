#ifndef EMPLOIDUTEMPS_H
#define EMPLOIDUTEMPS_H

#include <QDialog>
#include <QDateTime>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QTime>
#include <functional>

class QTableWidget;
class QLabel;
class QComboBox;
class QLineEdit;

/*
 * Emploi du temps hebdomadaire d'un évaluateur (colonne DUREE de la table EVALUATEUR).
 *   - jours    : Lundi (0) ... Samedi (5)
 *   - horaires : 08:00 -> 17:00 uniquement, par tranches d'une heure
 */
struct Creneau
{
    int     jour = 0;          // 0 = Lundi ... 5 = Samedi
    QTime   debut;             // 08:00 ... 17:00
    QTime   fin;               // 09:00 ... 17:00
    QString classe;            // inutilisé (conservé pour compatibilité du format DUREE)
    QString module;            // ex. Smart Campus
};

namespace EmploiDuTemps
{
constexpr int kHeureDebut = 8;    // 08:00
constexpr int kHeureFin   = 17;   // 17:00 (la journée va de 08:00 à 17:00)
constexpr int kNbJours    = 6;    // Lundi ... Samedi
constexpr int kHeuresLibresMin = 4; // il faut 4 h LIBRES CONSÉCUTIVES (journée 08:00-17:00 : 9 h - 5 h de cours max)

QStringList nomsJours();
QString     nomJour(int jour);

// --- Sérialisation (texte stocké dans la colonne DUREE) ----------------------------
QString         serialiser(const QList<Creneau> &planning);
QList<Creneau>  deserialiser(const QString &texte);

// Les créneaux de l'emploi du temps sont des séances d'ENSEIGNEMENT (couleur rose = occupé).
// Les heures libres (couleur verte) sont celles où l'évaluateur peut évaluer un projet.
// RÈGLE : une évaluation demande 4 heures LIBRES À LA FILE (consécutives) dans la journée 08:00 – 17:00.
//   - Seules les plages libres d'au moins 4 h consécutives sont vertes ;
//   - un jour sans plage de 4 h consécutives (ex. cours de 09:00 à 14:00 : il ne reste que 3 h) est indisponible ;
//   - Lundi – Samedi, 08:00 – 17:00.
int heuresCours(const QList<Creneau> &planning, int jour);        // total d'heures de cours ce jour

// Plages libres continues d'au moins 4 h d'un jour : paires (heure de début, heure de fin).
QList<QPair<int,int>> plagesLibres(const QList<Creneau> &planning, int jour);

// STATUT « Actif » (affiché dans la liste, utilisé pour affecter un évaluateur à un projet) :
// l'évaluateur a un emploi du temps ET au moins un jour avec une plage libre de 4 h consécutives.
bool        estActif(const QList<Creneau> &planning);
QStringList joursLibres(const QList<Creneau> &planning);          // jours ayant une plage libre >= 4 h
QString     plagesTexte(const QList<Creneau> &planning);          // ex. « Lundi 13:00–17:00, Samedi 08:00–17:00 »
QString     descriptionActivite(const QList<Creneau> &planning, const QDateTime &instant);

// --- Détection automatique de la disponibilité --------------------------------------
// Jour et heure lus sur l'horloge du système : aucune saisie manuelle.
bool estDisponible(const QList<Creneau> &planning, const QDateTime &instant);
bool estDisponibleMaintenant(const QList<Creneau> &planning);        // QDateTime::currentDateTime()
// Créneau couvrant l'instant donné (nullptr si aucun).
const Creneau *creneauA(const QList<Creneau> &planning, const QDateTime &instant);
// Ex. : "Disponible — Lundi 10:00 (3A12, C++)" / "Non disponible — Dimanche 10:00"
QString descriptionDisponibilite(const QList<Creneau> &planning, const QDateTime &instant);

// --- Oracle : colonne DUREE de la table EVALUATEUR (SQL dans evaluateur.cpp) --------
bool enregistrerDansOracle(const QString &idEvaluateur, const QList<Creneau> &planning,
                           QString *err = nullptr);
bool chargerDepuisOracle(const QString &idEvaluateur, QList<Creneau> &planning,
                         QString *err = nullptr);
} // namespace EmploiDuTemps


/*
 * Petite fenêtre « Nouveau / Modifier un créneau ».
 */
class DialogCreneau : public QDialog
{
    Q_OBJECT
public:
    // Renvoie un message d'erreur (ex. chevauchement) ou une chaîne vide si le créneau est valide.
    using Verification = std::function<QString(const Creneau &)>;

    // existant = true : le créneau est modifié (bouton Supprimer affiché)
    DialogCreneau(const Creneau &initial, bool existant, Verification verification,
                  QWidget *parent = nullptr);

    Creneau creneau() const;
    bool    suppressionDemandee() const { return m_supprimer; }

private slots:
    void debutChange();
    void valider();

private:
    QComboBox *m_jour, *m_debut, *m_fin, *m_module;
    Verification m_verification;
    bool m_supprimer = false;
};


/*
 * Fenêtre modale « Durée » : emploi du temps hebdomadaire (façon Google Calendar).
 */
class DialogEmploiDuTemps : public QDialog
{
    Q_OBJECT
public:
    // idOracle non vide : l'évaluateur existe déjà dans Oracle -> « Enregistrer » écrit
    //                     directement dans la colonne DUREE.
    // idOracle vide     : nouvel évaluateur -> le planning est renvoyé au formulaire et
    //                     stocké dans Oracle au clic sur « Ajouter ».
    DialogEmploiDuTemps(const QString &titreEvaluateur, const QList<Creneau> &planning,
                        const QString &idOracle, QWidget *parent = nullptr);

    QList<Creneau> planning() const { return m_planning; }

private slots:
    void celluleCliquee(int ligne, int colonne);
    void enregistrerTout();

private:
    void rafraichirGrille();
    int  indexCreneauSur(int jour, int heure) const;       // -1 si cellule libre
    bool chevauche(const Creneau &c, int ignorer) const;

    QTableWidget  *m_table;
    QLabel        *m_info;
    QList<Creneau> m_planning;
    QString        m_idOracle;
};

#endif // EMPLOIDUTEMPS_H
