#include "ProjetDAO.h"
#include "connection.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QDate>
#include <QDateTime>

bool ProjetDAO::ouvrir()
{
    Connection &connection = Connection::createInstance();
    if (!connection.createConnection()) {
        m_erreur = connection.lastError();
        return false;
    }
    return true;
}

QString ProjetDAO::derniereErreur() const { return m_erreur; }

bool ProjetDAO::ajouter(const Projet &p)
{
    QSqlDatabase db = Connection::createInstance().database();
    QSqlQuery q(db);
    const QString id = p.id().isEmpty()
        ? QString::number(QDateTime::currentMSecsSinceEpoch()) : p.id();
    q.prepare("INSERT INTO PROJET (IDPROJET, NOM, DESCRIPTION, STATUT, CATEGORIE, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE) "
              "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(id);
    q.addBindValue(p.nom());
    q.addBindValue(p.description());
    q.addBindValue(p.statut());
    q.addBindValue(p.categorie());
    q.addBindValue(p.equipe());
    q.addBindValue(p.documentation());
    q.addBindValue(p.codeSource());
    q.addBindValue(p.demo());
    q.addBindValue(p.deadline().isValid() ? QVariant(p.deadline()) : QVariant());
    if (!q.exec()) { m_erreur = q.lastError().text(); return false; }
    return true;
}

bool ProjetDAO::modifier(const Projet &p)
{
    QSqlDatabase db = Connection::createInstance().database();
    QSqlQuery q(db);
    q.prepare("UPDATE PROJET SET NOM=?, DESCRIPTION=?, STATUT=?, CATEGORIE=?, EQUIPE=?, DOCUMENTATION=?, CODE_SOURCE=?, DEMO=?, DEADLINE=? WHERE IDPROJET=?");
    q.addBindValue(p.nom());
    q.addBindValue(p.description());
    q.addBindValue(p.statut());
    q.addBindValue(p.categorie());
    q.addBindValue(p.equipe());
    q.addBindValue(p.documentation());
    q.addBindValue(p.codeSource());
    q.addBindValue(p.demo());
    q.addBindValue(p.deadline().isValid() ? QVariant(p.deadline()) : QVariant());
    q.addBindValue(p.id());
    if (!q.exec()) { m_erreur = q.lastError().text(); return false; }
    if (q.numRowsAffected() == 0) { m_erreur = "Aucun projet trouvé pour cet identifiant."; return false; }
    return true;
}

bool ProjetDAO::supprimer(const QString &id)
{
    QSqlDatabase db = Connection::createInstance().database();
    QSqlQuery q(db);
    q.prepare("DELETE FROM PROJET WHERE IDPROJET=?");
    q.addBindValue(id);
    if (!q.exec()) { m_erreur = q.lastError().text(); return false; }
    if (q.numRowsAffected() == 0) { m_erreur = "Aucun projet trouvé pour cet identifiant."; return false; }
    return true;
}

QList<Projet> ProjetDAO::tous(const QString &recherche, const QString &tri)
{
    QList<Projet> result;
    QSqlDatabase db = Connection::createInstance().database();
    QString sql = "SELECT IDPROJET, NOM, CATEGORIE, STATUT, EQUIPE, DOCUMENTATION, CODE_SOURCE, DEMO, DEADLINE, DESCRIPTION FROM PROJET WHERE UPPER(NOM) LIKE UPPER(?)";

    // Les fragments ORDER BY sont choisis dans une liste blanche (aucune donnée utilisateur
    // n'est injectée directement dans la requête SQL).
    if (tri == "id_asc")
        sql += " ORDER BY IDPROJET ASC";
    else if (tri == "id_desc")
        sql += " ORDER BY IDPROJET DESC";
    else if (tri == "nom_desc")
        sql += " ORDER BY UPPER(NOM) DESC, IDPROJET ASC";
    else if (tri == "nom_asc")
        sql += " ORDER BY UPPER(NOM) ASC, IDPROJET ASC";
    else
        sql += " ORDER BY IDPROJET DESC"; // Tri par défaut
    QSqlQuery q(db);
    q.prepare(sql);
    q.addBindValue("%" + recherche + "%");
    if (!q.exec()) { m_erreur = q.lastError().text(); return result; }
    while (q.next()) {
        const QDate date = q.value(8).toDate();
        result.append(Projet(q.value(0).toString(), q.value(1).toString(),
            q.value(2).toString(), q.value(3).toString(), q.value(4).toString(),
            q.value(5).toString(), q.value(6).toString(), q.value(7).toString(), date,
            q.value(9).toString()));
    }
    return result;
}

bool ProjetDAO::existeNom(const QString &nom, const QString &saufId)
{
    QSqlDatabase db = Connection::createInstance().database();
    QSqlQuery q(db);
    q.prepare("SELECT COUNT(*) FROM PROJET WHERE UPPER(TRIM(NOM))=UPPER(TRIM(?)) AND (? IS NULL OR IDPROJET <> ?)");
    q.addBindValue(nom.trimmed());
    q.addBindValue(saufId.isEmpty() ? QVariant() : QVariant(saufId));
    q.addBindValue(saufId.isEmpty() ? QVariant() : QVariant(saufId));
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}
