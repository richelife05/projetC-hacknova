#include "evaluateur.h"
#include "connection.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QRegularExpression>
#include <QVariant>
#include <QDebug>

/*
 * Table Oracle EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE).
 * Toutes les opérations sont des requêtes SQL écrites en clair dans ce fichier.
 */

// Base Oracle (reconnecte si la session a été perdue).
static QSqlDatabase db()
{
    Connection &c = Connection::createInstance();
    c.verifier();
    return c.database();
}

// DUREE était VARCHAR2(20) : trop court pour un emploi du temps. On agrandit la colonne
// (ou on la crée si elle n'existe pas) une seule fois, par requêtes SQL (ALTER TABLE).
static void assurerColonneDuree()
{
    static bool fait = false;
    if (fait) return;

    Connection &c = Connection::createInstance();
    if (!c.isConnected()) return;
    c.verifier();

    QSqlQuery q(c.database());
    if (!q.exec("SELECT data_type, char_length FROM all_tab_columns "
                "WHERE table_name = 'EVALUATEUR' AND column_name = 'DUREE' "
                "ORDER BY CASE WHEN owner = SYS_CONTEXT('USERENV','CURRENT_SCHEMA') THEN 0 ELSE 1 END")) {
        qWarning().noquote() << "Lecture colonne DUREE :" << q.lastError().text();
        return;
    }
    fait = true;

    QSqlQuery ddl(c.database());
    if (!q.next()) {
        if (!ddl.exec("ALTER TABLE EVALUATEUR ADD (DUREE VARCHAR2(4000))"))
            qWarning().noquote() << "ALTER TABLE (ADD DUREE) :" << ddl.lastError().text();
        return;
    }
    const QString type = q.value(0).toString().toUpper();
    const int longueur = q.value(1).toInt();
    if (type.contains("CHAR") && longueur < 4000) {
        if (!ddl.exec("ALTER TABLE EVALUATEUR MODIFY (DUREE VARCHAR2(4000))"))
            qWarning().noquote() << "ALTER TABLE (MODIFY DUREE) :" << ddl.lastError().text();
    }
}

// Ajoute la colonne SPECIALITE si elle n'existe pas (une seule fois).
static void assurerColonneSpecialite()
{
    static bool fait = false;
    if (fait) return;

    Connection &c = Connection::createInstance();
    if (!c.isConnected()) return;
    c.verifier();

    QSqlQuery q(c.database());
    if (!q.exec("SELECT COUNT(*) FROM all_tab_columns "
                "WHERE table_name = 'EVALUATEUR' AND column_name = 'SPECIALITE'")) {
        qWarning().noquote() << "Lecture colonne SPECIALITE :" << q.lastError().text();
        return;
    }
    fait = true;
    if (q.next() && q.value(0).toInt() > 0) return;

    QSqlQuery ddl(c.database());
    if (!ddl.exec("ALTER TABLE EVALUATEUR ADD (SPECIALITE VARCHAR2(200))"))
        qWarning().noquote() << "ALTER TABLE (ADD SPECIALITE) :" << ddl.lastError().text();
}

// Colonnes utilisées par le contrôle d'accès RFID. Chaque évaluateur commence INACTIF.
static void assurerColonnesRfid()
{
    static bool fait = false;
    if (fait) return;
    Connection &c = Connection::createInstance();
    if (!c.isConnected()) return;
    c.verifier();

    const QList<QPair<QString, QString>> colonnes = {
        {"RFID_UID", "VARCHAR2(50)"},
        {"STATUT_ACCES", "VARCHAR2(10) DEFAULT 'INACTIF' NOT NULL"},
        {"DISPONIBILITE", "VARCHAR2(10) DEFAULT 'ABSENT' NOT NULL"}
    };
    for (const auto &col : colonnes) {
        QSqlQuery q(c.database());
        q.prepare("SELECT COUNT(*) FROM user_tab_columns WHERE table_name = 'EVALUATEUR' AND column_name = ?");
        q.addBindValue(col.first);
        if (!q.exec()) {
            qWarning().noquote() << "Lecture colonne RFID :" << q.lastError().text();
            return;
        }
        q.next();
        if (q.value(0).toInt() == 0) {
            QSqlQuery ddl(c.database());
            if (!ddl.exec(QString("ALTER TABLE EVALUATEUR ADD (%1 %2)").arg(col.first, col.second))) {
                qWarning().noquote() << "Ajout colonne" << col.first << ":" << ddl.lastError().text();
                return;
            }
        }
    }
    // Ne jamais remettre automatiquement les évaluateurs à ABSENT.
    // La présence est persistée dans Oracle par verifierBadge() et reste PRESENT
    // jusqu'à une modification explicite en base. Les nouvelles lignes reçoivent
    // ABSENT grâce à la valeur DEFAULT de la colonne.
    fait = true;
}

// Vérifie la connexion, prépare les colonnes puis teste la table avec un SELECT (aucune ligne lue).
static bool tablePrete(QString *err)
{
    Connection &c = Connection::createInstance();
    if (!c.isConnected()) {
        if (err) *err = c.lastError();
        return false;
    }
    assurerColonneDuree();
    assurerColonneSpecialite();
    assurerColonnesRfid();

    static bool verifiee = false;
    if (verifiee) return true;
    QSqlQuery q(db());
    if (!q.exec("SELECT ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE FROM EVALUATEUR WHERE 1 = 0")) {
        if (err) *err = "SELECT EVALUATEUR : " + q.lastError().text();
        return false;
    }
    verifiee = true;
    return true;
}

// COMMIT explicite (SQL) : garantit l'écriture réelle des INSERT / UPDATE / DELETE.
static void validerTransaction()
{
    QSqlQuery q(db());
    if (!q.exec("COMMIT"))
        qWarning().noquote() << "COMMIT :" << q.lastError().text();
}

// Type de la colonne ID_EVALUATEUR, lu dans le dictionnaire Oracle (requête SQL), mis en cache.
static bool idEstNumerique()
{
    static int cache = -1;
    if (cache >= 0) return cache == 1;

    QSqlQuery q(db());
    if (!q.exec("SELECT data_type FROM all_tab_columns "
                "WHERE table_name = 'EVALUATEUR' AND column_name = 'ID_EVALUATEUR' "
                "ORDER BY CASE WHEN owner = SYS_CONTEXT('USERENV','CURRENT_SCHEMA') THEN 0 ELSE 1 END")) {
        qWarning().noquote() << "Type ID_EVALUATEUR :" << q.lastError().text();
        return false;
    }
    if (!q.next()) return false;
    const QString type = q.value(0).toString().toUpper();
    cache = (type.contains("NUMBER") || type.contains("INT") || type.contains("FLOAT")) ? 1 : 0;
    return cache == 1;
}

// L'ID est un nombre si la colonne ID_EVALUATEUR est de type NUMBER, sinon du texte.
static QVariant valeurId(const QString &id)
{
    if (idEstNumerique()) {
        QString chiffres = id;
        chiffres.remove(QRegularExpression("[^0-9]"));
        // IMPORTANT : ne jamais lier un qlonglong via QODBC -> Oracle (SQL_BIGINT non supporté par
        // le pilote Oracle ODBC : « QODBC: unknown error »). On lie un int (SQL_INTEGER) à la place.
        const qlonglong n = chiffres.toLongLong();
        if (n >= 0 && n <= 2147483647LL) return QVariant(int(n));
        return QVariant(chiffres);      // très grand nombre : texte, Oracle le convertit en NUMBER
    }
    return id;
}


// ---------------------------------------------------------------------------
//  STATUT « ACTIF » CALCULÉ EN SQL (aucun calcul en C++)
//  DUREE = « jour|HHmm|HHmm|classe|module » séparés par « ; » (jour 0 = Lundi ... 5 = Samedi).
//  Un évaluateur est ACTIF = 1 s'il a au moins un créneau valide ET au moins un jour avec
//  4 heures libres consécutives entre 08:00 et 17:00 (sinon ACTIF = 0).
//    n   : numéros 1..60 (pour découper DUREE en créneaux)
//    tok : un créneau (texte) par ligne
//    cv  : créneaux valides (jour, début HHmm, fin HHmm plafonnée à 17:00)
//    fen : (évaluateur, jour, heure de début) pour lesquels les 4 heures qui suivent sont libres
//    act : évaluateurs ayant au moins une fenêtre libre
// ---------------------------------------------------------------------------
static const char *kWithActifs =
    "WITH n AS (SELECT LEVEL AS k FROM DUAL CONNECT BY LEVEL <= 60), "
    "tok AS (SELECT e.ID_EVALUATEUR AS id, REGEXP_SUBSTR(e.DUREE, '[^;]+', 1, n.k) AS t "
    "          FROM EVALUATEUR e JOIN n ON n.k <= REGEXP_COUNT(e.DUREE, ';') + 1 "
    "         WHERE e.DUREE IS NOT NULL), "
    "cv AS (SELECT id, jour, dn, fn FROM ("
    "         SELECT id, "
    "                CASE WHEN ok = 1 THEN TO_NUMBER(REGEXP_SUBSTR(t, '[^|]+', 1, 1)) END AS jour, "
    "                CASE WHEN ok = 1 THEN TO_NUMBER(REGEXP_SUBSTR(t, '[^|]+', 1, 2)) END AS dn, "
    "                CASE WHEN ok = 1 THEN LEAST(TO_NUMBER(REGEXP_SUBSTR(t, '[^|]+', 1, 3)), 1700) END AS fn "
    "           FROM (SELECT id, t, CASE WHEN REGEXP_LIKE(t, "
    "                   '^[0-5]\\|([01][0-9]|2[0-3])[0-5][0-9]\\|([01][0-9]|2[0-3])[0-5][0-9]\\|[^|]*\\|[^|]*$') "
    "                 THEN 1 ELSE 0 END AS ok FROM tok)) "
    "        WHERE dn >= 800 AND dn < 1700 AND dn < fn), "
    "jr AS (SELECT LEVEL - 1 AS jour FROM DUAL CONNECT BY LEVEL <= 6), "
    "hd AS (SELECT LEVEL + 7 AS heure FROM DUAL CONNECT BY LEVEL <= 6), "
    "fen AS (SELECT p.id, jr.jour, hd.heure "
    "          FROM (SELECT DISTINCT id FROM cv) p CROSS JOIN jr CROSS JOIN hd "
    "         WHERE NOT EXISTS (SELECT 1 FROM cv x WHERE x.id = p.id AND x.jour = jr.jour "
    "                              AND FLOOR(x.dn / 100) < hd.heure + 4 AND FLOOR(x.fn / 100) > hd.heure)), "
    "act AS (SELECT DISTINCT id FROM fen) ";

// Requête de base : les colonnes de EVALUATEUR + ACTIF (0 / 1)
static QString sqlEvaluateursAvecActif()
{
    return QString::fromLatin1(kWithActifs) +
           "SELECT e.ID_EVALUATEUR, e.NOM, e.PRENOM, e.DUREE, e.SPECIALITE, "
           "       CASE WHEN act.id IS NULL THEN 0 ELSE 1 END AS ACTIF, e.DISPONIBILITE "
           "  FROM EVALUATEUR e LEFT JOIN act ON act.id = e.ID_EVALUATEUR";
}

bool Evaluateur::initialiser(QString *err) { return tablePrete(err); }

// Réinitialisation UNE SEULE FOIS au démarrage complet de Qt.
// Ensuite, aucun rafraîchissement ne remet les évaluateurs à ABSENT.
// Un badge valide passe la ligne correspondante à PRESENT et le COMMIT
// conserve cette valeur dans Oracle jusqu'au prochain lancement de l'application.
bool Evaluateur::reinitialiserPresencesAuDemarrage(QString *err)
{
    if (!tablePrete(err)) return false;

    QSqlQuery q(db());
    if (!q.exec("UPDATE EVALUATEUR SET DISPONIBILITE = 'ABSENT'")) {
        if (err) *err = "Réinitialisation des présences au démarrage : " + q.lastError().text();
        return false;
    }

    QSqlQuery commit(db());
    if (!commit.exec("COMMIT")) {
        if (err) *err = "COMMIT des présences au démarrage : " + commit.lastError().text();
        return false;
    }
    return true;
}

bool Evaluateur::idNumerique() { return Connection::createInstance().isConnected() && idEstNumerique(); }

// ---------------------------------------------------------------------------
//  SELECT MAX(ID_EVALUATEUR) + 1 : identifiant libre suivant
// ---------------------------------------------------------------------------
QString Evaluateur::prochainId()
{
    if (!tablePrete(nullptr)) return QString();
    QSqlQuery q(db());
    if (idEstNumerique()) {
        if (q.exec("SELECT NVL(MAX(ID_EVALUATEUR), 0) + 1 FROM EVALUATEUR") && q.next())
            return QString::number(q.value(0).toLongLong());
        qWarning().noquote() << "SELECT MAX(ID_EVALUATEUR) :" << q.lastError().text();
        return QString();
    }
    if (q.exec("SELECT NVL(MAX(TO_NUMBER(REGEXP_SUBSTR(ID_EVALUATEUR, '[0-9]+$'))), 0) + 1 FROM EVALUATEUR")
        && q.next())
        return QString("E%1").arg(q.value(0).toLongLong(), 3, 10, QChar('0'));
    qWarning().noquote() << "SELECT MAX(ID_EVALUATEUR) :" << q.lastError().text();
    return QString();
}

// ---------------------------------------------------------------------------
//  INSERT : ajouter un évaluateur
// ---------------------------------------------------------------------------
bool Evaluateur::ajouter(QString *err) const
{
    if (!tablePrete(err)) return false;

    QSqlQuery query(db());
    query.prepare("INSERT INTO EVALUATEUR (ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE) "
                  "VALUES (?, ?, ?, ?, ?)");
    query.addBindValue(valeurId(id));
    query.addBindValue(nom);
    query.addBindValue(prenom);
    query.addBindValue(duree);
    query.addBindValue(projet);          // SPECIALITE (vide = NULL dans Oracle)

    if (!query.exec()) {
        qWarning().noquote() << "INSERT EVALUATEUR :" << query.lastError().text();
        if (err) *err = "INSERT EVALUATEUR : " + query.lastError().text();
        return false;
    }
    validerTransaction();
    return true;
}

// ---------------------------------------------------------------------------
//  UPDATE : modifier un évaluateur (l'ID n'est pas modifiable, il sert de WHERE)
// ---------------------------------------------------------------------------
bool Evaluateur::modifier(const QString &ancienId, QString *err) const
{
    if (!tablePrete(err)) return false;

    QSqlQuery query(db());
    query.prepare("UPDATE EVALUATEUR "
                  "SET NOM = ?, PRENOM = ?, DUREE = ? "
                  "WHERE ID_EVALUATEUR = ?");
    query.addBindValue(nom);
    query.addBindValue(prenom);
    query.addBindValue(duree);
    query.addBindValue(valeurId(ancienId));

    if (!query.exec()) {
        qWarning().noquote() << "UPDATE EVALUATEUR :" << query.lastError().text();
        if (err) *err = "UPDATE EVALUATEUR : " + query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() == 0) {
        if (err) *err = QString("Aucune ligne modifiée : l'identifiant « %1 » n'existe pas.").arg(ancienId);
        return false;
    }
    validerTransaction();
    return true;
}

// ---------------------------------------------------------------------------
//  DELETE en cascade : supprime d'abord les lignes des tables filles (clés étrangères lues
//  dans le dictionnaire Oracle par des requêtes SQL), puis la ligne elle-même.
// ---------------------------------------------------------------------------
static bool supprimerLignes(QSqlDatabase d, const QString &owner, const QString &table,
                            const QString &col, const QVariant &val, int profondeur, QString *err)
{
    if (profondeur > 5) { *err = "Dépendances trop profondes (relation circulaire ?)."; return false; }
    const QString cible = QString("\"%1\".\"%2\"").arg(owner, table);

    struct Enfant { QString owner, table, cons, pk; };
    QList<Enfant> enfants;
    {
        QSqlQuery fk(d);
        fk.prepare("SELECT f.owner, f.table_name, f.constraint_name, p.constraint_name "
                   "FROM all_constraints f JOIN all_constraints p "
                   "ON f.r_owner = p.owner AND f.r_constraint_name = p.constraint_name "
                   "WHERE f.constraint_type = 'R' AND p.owner = ? AND p.table_name = ?");
        fk.addBindValue(owner);
        fk.addBindValue(table);
        if (!fk.exec()) { *err = fk.lastError().text(); return false; }
        while (fk.next())
            enfants.append({fk.value(0).toString(), fk.value(1).toString(),
                            fk.value(2).toString(), fk.value(3).toString()});
    }

    auto colonnes = [&d](const QString &o, const QString &cons) {
        QStringList l;
        QSqlQuery q(d);
        q.prepare("SELECT column_name FROM all_cons_columns "
                  "WHERE owner = ? AND constraint_name = ? ORDER BY position");
        q.addBindValue(o);
        q.addBindValue(cons);
        if (q.exec()) while (q.next()) l << q.value(0).toString();
        return l;
    };

    for (const Enfant &e : enfants) {
        const QStringList colFk = colonnes(e.owner, e.cons);
        const QStringList colRef = colonnes(owner, e.pk);
        if (colFk.size() != 1 || colRef.size() != 1) continue;   // clé composée : non gérée

        QSqlQuery sel(d);
        sel.prepare(QString("SELECT \"%1\" FROM %2 WHERE \"%3\" = ?").arg(colRef[0], cible, col));
        sel.addBindValue(val);
        if (!sel.exec()) { *err = sel.lastError().text(); return false; }
        QVariantList valeurs;
        while (sel.next()) valeurs << sel.value(0);

        for (const QVariant &v : valeurs)
            if (!supprimerLignes(d, e.owner, e.table, colFk[0], v, profondeur + 1, err))
                return false;
    }

    QSqlQuery del(d);
    del.prepare(QString("DELETE FROM %1 WHERE \"%2\" = ?").arg(cible, col));
    del.addBindValue(val);
    if (!del.exec()) { *err = del.lastError().text(); return false; }
    return true;
}

// ---------------------------------------------------------------------------
//  DELETE : supprimer un évaluateur
//  (cascade = true : supprime aussi les lignes liées dans les autres tables)
// ---------------------------------------------------------------------------
bool Evaluateur::supprimer(const QString &id, QString *err, bool cascade)
{
    if (!tablePrete(err)) return false;

    if (cascade) {
        QSqlDatabase d = db();
        QSqlQuery schema(d);
        QString owner;
        if (schema.exec("SELECT SYS_CONTEXT('USERENV','CURRENT_SCHEMA') FROM DUAL") && schema.next())
            owner = schema.value(0).toString();
        if (owner.isEmpty()) {
            if (err) *err = "Schéma Oracle introuvable : " + schema.lastError().text();
            return false;
        }
        const bool transaction = d.transaction();     // tout ou rien
        QString e;
        if (supprimerLignes(d, owner, "EVALUATEUR", "ID_EVALUATEUR", valeurId(id), 0, &e)) {
            if (transaction) d.commit(); else validerTransaction();
            return true;
        }
        if (transaction) d.rollback();
        if (err) *err = e;
        return false;
    }

    QSqlQuery query(db());
    query.prepare("DELETE FROM EVALUATEUR WHERE ID_EVALUATEUR = ?");
    query.addBindValue(valeurId(id));

    if (!query.exec()) {
        qWarning().noquote() << "DELETE EVALUATEUR :" << query.lastError().text();
        if (err) *err = query.lastError().text();      // ex. ORA-02292 : évaluateur utilisé ailleurs
        return false;
    }
    if (query.numRowsAffected() == 0) {
        if (err) *err = QString("Aucune ligne supprimée : l'identifiant « %1 » n'existe pas.").arg(id);
        return false;
    }
    validerTransaction();
    return true;
}

// ---------------------------------------------------------------------------
//  SELECT : lister / rechercher / trier (WHERE ... LIKE, ORDER BY)
// ---------------------------------------------------------------------------
bool Evaluateur::lister(QList<Evaluateur> &resultat, QString *err, const QString &recherche, Tri tri)
{
    resultat.clear();
    if (!tablePrete(err)) return false;

    // SELECT (WITH ... calcul de ACTIF) ... WHERE ... LIKE ... ORDER BY ...
    QString sql = sqlEvaluateursAvecActif();
    const QString texte = recherche.trimmed();
    if (!texte.isEmpty())
        sql += " WHERE (TO_CHAR(e.ID_EVALUATEUR) LIKE UPPER(?) ESCAPE '\\'"
               " OR UPPER(e.NOM) LIKE UPPER(?) ESCAPE '\\'"
               " OR UPPER(e.PRENOM) LIKE UPPER(?) ESCAPE '\\')";
    switch (tri) {
    case Tri::NomCroissant:  sql += " ORDER BY UPPER(e.NOM) ASC, e.ID_EVALUATEUR";  break;
    case Tri::NomDecroissant: sql += " ORDER BY UPPER(e.NOM) DESC, e.ID_EVALUATEUR"; break;
    default:                 sql += " ORDER BY e.ID_EVALUATEUR";                    break;
    }

    QSqlQuery query(db());
    query.prepare(sql);
    if (!texte.isEmpty()) {
        QString motif = texte;
        motif.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_");   // caractères joker littéraux
        motif = "%" + motif + "%";
        query.addBindValue(motif);
        query.addBindValue(motif);
        query.addBindValue(motif);
    }
    if (!query.exec()) {
        qWarning().noquote() << "SELECT EVALUATEUR :" << query.lastError().text();
        if (err) *err = "SELECT EVALUATEUR : " + query.lastError().text();
        return false;
    }
    while (query.next()) {
        Evaluateur e(query.value(0).toString(), query.value(1).toString(),
                     query.value(2).toString(), query.value(3).toString(),
                     query.value(4).toString());
        e.actif = query.value(5).toInt() == 1;
        e.disponibilitePresence = query.value(6).toString().trimmed().toUpper();
        if (e.disponibilitePresence.isEmpty()) e.disponibilitePresence = "ABSENT";
        resultat.append(e);
    }
    return true;
}

// ---------------------------------------------------------------------------
//  SELECT COUNT(*) : l'identifiant existe-t-il déjà ?
// ---------------------------------------------------------------------------
bool Evaluateur::existe(const QString &id, bool &present, QString *err)
{
    present = false;
    if (!tablePrete(err)) return false;
    QSqlQuery query(db());
    query.prepare("SELECT COUNT(*) FROM EVALUATEUR WHERE ID_EVALUATEUR = ?");
    query.addBindValue(valeurId(id));
    bool ok = query.exec() && query.next();
    if (!ok) {
        // Secours : même requête sans paramètre lié (l'ID est nettoyé : chiffres seulement, ou apostrophes doublées).
        QString litteral;
        if (idEstNumerique()) {
            QString chiffres = id;
            chiffres.remove(QRegularExpression("[^0-9]"));
            litteral = chiffres.isEmpty() ? QStringLiteral("0") : chiffres;
        } else {
            QString t = id;
            t.replace("'", "''");
            litteral = "'" + t + "'";
        }
        QSqlQuery q2(db());
        ok = q2.exec("SELECT COUNT(*) FROM EVALUATEUR WHERE ID_EVALUATEUR = " + litteral) && q2.next();
        if (!ok) {
            if (err) *err = "SELECT COUNT(*) : " + q2.lastError().text();
            return false;
        }
        present = q2.value(0).toInt() > 0;
        return true;
    }
    present = query.value(0).toInt() > 0;
    return true;
}

// ---------------------------------------------------------------------------
//  Statistiques : UNE requête SQL (total = COUNT(*), actifs = SUM(ACTIF)), le statut ACTIF
//  étant calculé dans la requête (règle des 4 h libres consécutives).
// ---------------------------------------------------------------------------
bool Evaluateur::statistiques(int &total, int &actifs, QString *err)
{
    total = 0;
    actifs = 0;
    if (!tablePrete(err)) return false;

    QSqlQuery query(db());
    const QString sql = QString::fromLatin1(kWithActifs) +
        "SELECT COUNT(*), NVL(SUM(CASE WHEN act.id IS NULL THEN 0 ELSE 1 END), 0) "
        "  FROM EVALUATEUR e LEFT JOIN act ON act.id = e.ID_EVALUATEUR";
    if (!query.exec(sql) || !query.next()) {
        if (err) *err = "SELECT COUNT(*), SUM(ACTIF) : " + query.lastError().text();
        return false;
    }
    total = query.value(0).toInt();
    actifs = query.value(1).toInt();
    return true;
}

// ---------------------------------------------------------------------------
//  Métier 2 : évaluateurs ACTIFS (calcul SQL) dont la liste de spécialités contient exactement
//  la spécialité demandée (liste séparée par « , » ou « ; », comparaison sans casse et sans espaces superflus).
// ---------------------------------------------------------------------------
bool Evaluateur::parSpecialite(const QString &specialiteNormalisee, QStringList &ids, QString *err)
{
    ids.clear();
    if (!tablePrete(err)) return false;
    QSqlQuery query(db());
    query.prepare(QString::fromLatin1(kWithActifs) +
                  "SELECT e.ID_EVALUATEUR FROM EVALUATEUR e JOIN act ON act.id = e.ID_EVALUATEUR "
                  "WHERE e.SPECIALITE IS NOT NULL "
                  "AND INSTR(';' || REGEXP_REPLACE(REGEXP_REPLACE(LOWER(TRIM(e.SPECIALITE)), '[[:space:]]+', ' '), "
                  "' ?[,;] ?', ';') || ';', ';' || ? || ';') > 0 "
                  "ORDER BY e.ID_EVALUATEUR");
    query.addBindValue(specialiteNormalisee);
    if (!query.exec()) {
        if (err) *err = "SELECT (spécialité) : " + query.lastError().text();
        return false;
    }
    while (query.next()) ids << query.value(0).toString();
    return true;
}

// ---------------------------------------------------------------------------
//  Métier 1 : score, compatibilité, recommandation et RANG calculés par UNE requête SQL.
//    base  = Technique x 50 % + Innovation x 20 % + Faisabilité x 20 % + Présentation x 10 %
//    bonus = 2 h : 20 % | 3 h : 15 % | 4 h : 10 % | 5 h : 0 %      score = LEAST(20, base x (1 + bonus))
//    rang  = RANK() OVER (ORDER BY score (décroissant), durée (croissante), membres (croissant))
// ---------------------------------------------------------------------------
bool Evaluateur::scoresGroupes(const QVector<SaisieGroupe> &saisies, QVector<ResultatGroupe> &resultat, QString *err)
{
    resultat.clear();
    if (saisies.isEmpty()) return true;
    Connection &cx = Connection::createInstance();
    if (!cx.verifier()) {
        if (err) *err = cx.lastError();
        return false;
    }

    QStringList lignes;
    for (const SaisieGroupe &s : saisies) {
        QString g = s.groupe;
        g.replace("'", "''");
        lignes << QString("SELECT '%1' AS groupe, %2 AS technique, %3 AS innovation, %4 AS faisabilite, "
                          "%5 AS presentation, %6 AS heures, %7 AS membres FROM DUAL")
                      .arg(g)
                      .arg(QString::number(s.technique, 'f', 1))
                      .arg(QString::number(s.innovation, 'f', 1))
                      .arg(QString::number(s.faisabilite, 'f', 1))
                      .arg(QString::number(s.presentation, 'f', 1))
                      .arg(s.heures)
                      .arg(s.membres);
    }
    const QString sql =
        "WITH saisie AS (" + lignes.join(" UNION ALL ") + "), "
        "calc AS (SELECT groupe, heures, membres, "
        "                technique * 0.5 + innovation * 0.2 + faisabilite * 0.2 + presentation * 0.1 AS base, "
        "                CASE heures WHEN 2 THEN 0.20 WHEN 3 THEN 0.15 WHEN 4 THEN 0.10 ELSE 0 END AS bonus "
        "           FROM saisie), "
        "sc AS (SELECT calc.*, LEAST(20, base * (1 + bonus)) AS score FROM calc) "
        "SELECT groupe, base, bonus, score, score / 20 * 100 AS compat, ROUND(score * 100) AS score_cent, "
        "       heures, membres, "
        "       CASE WHEN score >= 14 AND score / 20 * 100 >= 75 THEN 'Recommandé' ELSE 'À examiner' END AS reco, "
        "       RANK() OVER (ORDER BY ROUND(score * 100) DESC, heures ASC, membres ASC) AS rang "
        "  FROM sc ORDER BY rang, groupe";

    QSqlQuery q(cx.database());
    if (!q.exec(sql)) {
        qWarning().noquote() << "SELECT scores (Métier 1) :" << q.lastError().text();
        if (err) *err = "SELECT scores : " + q.lastError().text();
        return false;
    }
    while (q.next()) {
        ResultatGroupe r;
        r.groupe = q.value(0).toString();
        r.base = q.value(1).toDouble();
        r.bonus = q.value(2).toDouble();
        r.score = q.value(3).toDouble();
        r.compat = q.value(4).toDouble();
        r.scoreCent = q.value(5).toInt();
        r.heures = q.value(6).toInt();
        r.membres = q.value(7).toInt();
        r.recommandation = q.value(8).toString();
        r.rang = q.value(9).toInt();
        resultat.append(r);
    }
    return true;
}

// ---------------------------------------------------------------------------
//  Métier 2 : UNE requête SQL choisit l'évaluateur affecté = le premier (plus petit ID) évaluateur
//  ACTIF dont la liste de spécialités contient exactement la spécialité demandée.
// ---------------------------------------------------------------------------
bool Evaluateur::affecter(const QString &specialiteNormalisee, Evaluateur &trouve, bool &present, QString *err)
{
    present = false;
    trouve = Evaluateur();
    if (!tablePrete(err)) return false;
    QSqlQuery query(db());
    query.prepare(QString::fromLatin1(kWithActifs) +
                  "SELECT ID_EVALUATEUR, NOM, PRENOM, DUREE, SPECIALITE FROM ("
                  "  SELECT e.ID_EVALUATEUR, e.NOM, e.PRENOM, e.DUREE, e.SPECIALITE "
                  "    FROM EVALUATEUR e JOIN act ON act.id = e.ID_EVALUATEUR "
                  "   WHERE e.SPECIALITE IS NOT NULL "
                  "     AND INSTR(';' || REGEXP_REPLACE(REGEXP_REPLACE(LOWER(TRIM(e.SPECIALITE)), '[[:space:]]+', ' '), "
                  "         ' ?[,;] ?', ';') || ';', ';' || ? || ';') > 0 "
                  "   ORDER BY e.ID_EVALUATEUR) "
                  "WHERE ROWNUM = 1");
    query.addBindValue(specialiteNormalisee);
    if (!query.exec()) {
        qWarning().noquote() << "SELECT affectation :" << query.lastError().text();
        if (err) *err = "SELECT (affectation) : " + query.lastError().text();
        return false;
    }
    if (query.next()) {
        trouve = Evaluateur(query.value(0).toString(), query.value(1).toString(),
                            query.value(2).toString(), query.value(3).toString(),
                            query.value(4).toString());
        trouve.actif = true;
        present = true;
    }
    return true;
}

// ---------------------------------------------------------------------------
//  UPDATE unique : spécialité par défaut des évaluateurs qui n'en ont pas
//  (Réseaux, Green City, Smart Campus, FinTech Junior, Développement logiciel, par ordre d'ID).
// ---------------------------------------------------------------------------
bool Evaluateur::specialitesParDefaut(QString *err)
{
    if (!tablePrete(err)) return false;
    QSqlQuery query(db());
    const bool ok = query.exec(
        "UPDATE EVALUATEUR e SET e.SPECIALITE = ("
        "  SELECT CASE MOD(x.rn - 1, 5) "
        "           WHEN 0 THEN 'Réseaux' WHEN 1 THEN 'Green City' WHEN 2 THEN 'Smart Campus' "
        "           WHEN 3 THEN 'FinTech Junior' ELSE 'Développement logiciel' END "
        "    FROM (SELECT ID_EVALUATEUR AS id, ROW_NUMBER() OVER (ORDER BY ID_EVALUATEUR) AS rn FROM EVALUATEUR) x "
        "   WHERE x.id = e.ID_EVALUATEUR) "
        "WHERE e.SPECIALITE IS NULL OR TRIM(e.SPECIALITE) IS NULL");
    if (!ok) {
        if (err) *err = "UPDATE EVALUATEUR (SPECIALITE par défaut) : " + query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() > 0) validerTransaction();
    return true;
}

// ---------------------------------------------------------------------------
//  UPDATE de la colonne DUREE seule (bouton « Enregistrer » de l'emploi du temps)
// ---------------------------------------------------------------------------
bool Evaluateur::enregistrerDuree(const QString &id, const QString &duree, QString *err)
{
    if (!tablePrete(err)) return false;

    QSqlQuery query(db());
    query.prepare("UPDATE EVALUATEUR SET DUREE = ? WHERE ID_EVALUATEUR = ?");
    query.addBindValue(duree);
    query.addBindValue(valeurId(id));

    if (!query.exec()) {
        qWarning().noquote() << "UPDATE DUREE :" << query.lastError().text();
        if (err) *err = "UPDATE EVALUATEUR (DUREE) : " + query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() == 0) {
        if (err) *err = QString("Évaluateur « %1 » introuvable dans Oracle (aucune ligne modifiée).").arg(id);
        return false;
    }
    validerTransaction();

    // Vérification : on relit la valeur dans la base (SELECT) pour être sûr qu'elle y est vraiment.
    QString relu;
    QString erreurLecture;
    if (!chargerDuree(id, relu, &erreurLecture)) {
        if (err) *err = "Relecture impossible : " + erreurLecture;
        return false;
    }
    if (relu != duree) {
        if (err) *err = "La valeur n'a pas été écrite dans la colonne DUREE (relecture différente).";
        return false;
    }
    return true;
}

bool Evaluateur::chargerDuree(const QString &id, QString &duree, QString *err)
{
    duree.clear();
    if (!tablePrete(err)) return false;

    QSqlQuery query(db());
    query.prepare("SELECT DUREE FROM EVALUATEUR WHERE ID_EVALUATEUR = ?");
    query.addBindValue(valeurId(id));
    if (!query.exec()) {
        if (err) *err = query.lastError().text();
        return false;
    }
    if (query.next()) duree = query.value(0).toString();
    return true;
}

// ---------------------------------------------------------------------------
//  UPDATE de la colonne SPECIALITE seule (tableau « Spécialité(s) » du Métier 2)
// ---------------------------------------------------------------------------
bool Evaluateur::enregistrerSpecialite(const QString &id, const QString &specialite, QString *err)
{
    if (!tablePrete(err)) return false;

    QSqlQuery query(db());
    query.prepare("UPDATE EVALUATEUR SET SPECIALITE = ? WHERE ID_EVALUATEUR = ?");
    query.addBindValue(specialite);
    query.addBindValue(valeurId(id));
    if (!query.exec()) {
        if (err) *err = "UPDATE EVALUATEUR (SPECIALITE) : " + query.lastError().text();
        return false;
    }
    if (query.numRowsAffected() == 0) {
        if (err) *err = QString("Évaluateur « %1 » introuvable dans Oracle.").arg(id);
        return false;
    }
    validerTransaction();

    // Vérification par relecture (SELECT)
    QString relue;
    if (!chargerSpecialite(id, relue, err)) return false;
    if (relue != specialite) {
        if (err) *err = "La spécialité n'a pas été écrite dans la base (relecture différente).";
        return false;
    }
    return true;
}

bool Evaluateur::chargerSpecialite(const QString &id, QString &specialite, QString *err)
{
    specialite.clear();
    if (!tablePrete(err)) return false;
    QSqlQuery query(db());
    query.prepare("SELECT SPECIALITE FROM EVALUATEUR WHERE ID_EVALUATEUR = ?");
    query.addBindValue(valeurId(id));
    if (!query.exec()) {
        if (err) *err = "SELECT SPECIALITE : " + query.lastError().text();
        return false;
    }
    if (query.next()) specialite = query.value(0).toString();
    return true;
}


// ---------------------------------------------------------------------------
// CONTROLE D'ACCES RFID : recherche UID dans EVALUATEUR puis activation en base.
// Un UID inconnu est refuse et ne modifie aucune ligne.
// ---------------------------------------------------------------------------
bool Evaluateur::verifierBadge(const QString &uid, QString &idEvaluateur, QString *err)
{
    idEvaluateur.clear();
    const QString badge = uid.trimmed().toUpper();
    if (badge.isEmpty()) {
        if (err) *err = "UID RFID vide.";
        return false;
    }
    if (!tablePrete(err)) return false;

    QSqlQuery recherche(db());
    recherche.prepare("SELECT ID_EVALUATEUR FROM EVALUATEUR WHERE UPPER(TRIM(RFID_UID)) = ?");
    recherche.addBindValue(badge);
    if (!recherche.exec()) {
        if (err) *err = "Recherche du badge RFID : " + recherche.lastError().text();
        return false;
    }
    if (!recherche.next()) {
        if (err) *err = "Badge inconnu : aucun évaluateur ne correspond à cet UID.";
        return false;
    }

    idEvaluateur = recherche.value(0).toString();
    QSqlQuery activation(db());
    activation.prepare("UPDATE EVALUATEUR SET STATUT_ACCES = 'ACTIF', DISPONIBILITE = 'PRESENT' WHERE ID_EVALUATEUR = ?");
    activation.addBindValue(valeurId(idEvaluateur));
    if (!activation.exec()) {
        if (err) *err = "Activation de l'évaluateur : " + activation.lastError().text();
        idEvaluateur.clear();
        return false;
    }
    if (activation.numRowsAffected() != 1) {
        if (err) *err = "L'évaluateur associé au badge n'a pas pu être activé.";
        idEvaluateur.clear();
        return false;
    }
    validerTransaction();
    return true;
}
