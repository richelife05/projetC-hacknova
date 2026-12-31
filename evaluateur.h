#ifndef EVALUATEUR_H
#define EVALUATEUR_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QVector>

/*
 * Entité « Evaluateur » : TOUT l'accès aux données passe par des requêtes SQL Oracle
 * (table EVALUATEUR : ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE).
 * Le champ « projet » de la classe correspond à la colonne SPECIALITE.
 *
 *   ajouter()              -> INSERT
 *   modifier()             -> UPDATE (nom, prénom, durée)
 *   supprimer()            -> DELETE (avec option cascade : DELETE des tables filles)
 *   lister()               -> SELECT  (+ WHERE ... LIKE pour la recherche, + ORDER BY pour le tri)
 *   existe()               -> SELECT COUNT(*) ... WHERE ID_EVALUATEUR = ?
 *   statistiques()         -> SELECT COUNT(*) / SUM(ACTIF) (statut Actif calculé EN SQL)
 *   parSpecialite()        -> SELECT ... WHERE ACTIF = 1 AND INSTR(...) (Métier 2)
 *   affecter()             -> SELECT ... WHERE ACTIF = 1 AND INSTR(...) AND ROWNUM = 1 (Métier 2 : UN évaluateur)
 *   specialitesParDefaut() -> UPDATE ... SET SPECIALITE = CASE MOD(ROW_NUMBER() ...) (spécialités vides)
 *   scoresGroupes()        -> SELECT ... RANK() OVER (...) (Métier 1 : score + classement en SQL)
 *   prochainId()           -> SELECT MAX(ID_EVALUATEUR) + 1
 *   enregistrerDuree() / chargerDuree() / enregistrerSpecialite() / chargerSpecialite()
 *
 * La colonne DUREE contient l'emploi du temps hebdomadaire (texte, voir EmploiDuTemps::serialiser).
 * La disponibilité (Actif / Inactif) est calculée PAR UNE REQUÊTE SQL (WITH ... REGEXP_SUBSTR ...)
 * à partir de DUREE : elle n'est pas stockée. Règle : au moins un jour (Lundi - Samedi) avec
 * 4 heures libres consécutives entre 08:00 et 17:00. La colonne calculée s'appelle ACTIF (0 / 1).
 */
class Evaluateur
{
public:
    enum class Tri { Id, NomCroissant, NomDecroissant };   // ORDER BY ID / NOM ASC / NOM DESC

    Evaluateur() = default;
    Evaluateur(const QString &id, const QString &nom, const QString &prenom,
               const QString &duree, const QString &projet = QString())
        : id(id), nom(nom), prenom(prenom), duree(duree), projet(projet) {}

    QString id, nom, prenom, duree, projet;
    QString disponibilitePresence = "ABSENT"; // presence RFID pendant la session
    bool actif = false;     // colonne calculée ACTIF (SQL) : 4 h libres consécutives dans la semaine

    bool ajouter(QString *err = nullptr) const;                           // INSERT
    bool modifier(const QString &ancienId, QString *err = nullptr) const; // UPDATE
    static bool supprimer(const QString &id, QString *err = nullptr, bool cascade = false);   // DELETE

    // SELECT : recherche = texte cherché dans ID / NOM / PRENOM (LIKE), vide = tous les évaluateurs.
    static bool lister(QList<Evaluateur> &resultat, QString *err = nullptr,
                       const QString &recherche = QString(), Tri tri = Tri::Id);

    static bool existe(const QString &id, bool &present, QString *err = nullptr);          // SELECT COUNT(*)
    static bool statistiques(int &total, int &actifs, QString *err = nullptr);             // COUNT(*) + DUREE
    // Métier 2 : UNE requête renvoie l'évaluateur ACTIF (le plus petit ID) dont la spécialité correspond.
    static bool affecter(const QString &specialiteNormalisee, Evaluateur &trouve, bool &present, QString *err = nullptr);
    // Remplit par un UPDATE SQL les spécialités vides (5 valeurs par défaut, attribuées par ordre d'ID).
    static bool specialitesParDefaut(QString *err = nullptr);
    static bool parSpecialite(const QString &specialiteNormalisee, QStringList &ids, QString *err = nullptr);

    // Métier 1 : score, rang et recommandation calculés par UNE requête SQL.
    struct SaisieGroupe { QString groupe; double technique, innovation, faisabilite, presentation; int heures, membres; };
    struct ResultatGroupe { QString groupe; double base = 0, bonus = 0, score = 0, compat = 0;
                            int scoreCent = 0, heures = 0, membres = 0, rang = 0; QString recommandation; };
    static bool scoresGroupes(const QVector<SaisieGroupe> &saisies, QVector<ResultatGroupe> &resultat,
                              QString *err = nullptr);

    // Emploi du temps (colonne DUREE)
    static bool enregistrerDuree(const QString &id, const QString &duree, QString *err = nullptr);
    static bool chargerDuree(const QString &id, QString &duree, QString *err = nullptr);

    // Spécialité (colonne SPECIALITE) : modifiée depuis le Métier 2
    static bool enregistrerSpecialite(const QString &id, const QString &specialite, QString *err = nullptr);
    static bool chargerSpecialite(const QString &id, QString &specialite, QString *err = nullptr);

    static bool initialiser(QString *err = nullptr);  // vérifie la connexion, la table et les colonnes
    // Appelée une seule fois au lancement complet de l'application :
    // remet toutes les présences à ABSENT avant le premier scan RFID.
    static bool reinitialiserPresencesAuDemarrage(QString *err = nullptr);
    static QString prochainId();                       // identifiant libre suivant (SELECT MAX + 1)
    static bool idNumerique();                         // colonne ID_EVALUATEUR de type NUMBER ?
    // Retourne true si UID existe, active STATUT_ACCES dans Oracle et renvoie ID_EVALUATEUR.
    static bool verifierBadge(const QString &uid, QString &idEvaluateur, QString *err = nullptr);
};

#endif // EVALUATEUR_H
