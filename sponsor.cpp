#include "sponsor.h"
#include <QRegularExpression>
#include <QPrinter>
#include <QTextDocument>

SponsorManager::SponsorManager(const QString &id,
                               const QString &nomEntreprise,
                               const QString &contact,
                               const QString &statut,
                               const QString &typeSponsor,
                               double budgetDt)
    : idSponsor(id),
      nomEntreprise(nomEntreprise),
      contact(contact),
      statut(statut),
      typeSponsor(typeSponsor),
      budgetDt(budgetDt > 0.0 ? budgetDt : budgetParDefautPourType(typeSponsor)) {}

double SponsorManager::budgetParDefautPourType(const QString &typeSponsor) {
    const QString t = typeSponsor.trimmed();
    if (t.compare("Gold", Qt::CaseInsensitive) == 0 || t.compare("Or", Qt::CaseInsensitive) == 0) {
        return 5000.0;
    }
    if (t.compare("Silver", Qt::CaseInsensitive) == 0 || t.compare("Argent", Qt::CaseInsensitive) == 0) {
        return 2500.0;
    }
    return 1500.0;
}

bool SponsorManager::ajouter() {
    initialiserColonnesMetiers();

    QSqlQuery query;
    query.prepare("INSERT INTO SPONSOR (IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR, BUDGET_DT) "
                  "VALUES (:id, :nom, :contact, :statut, :type, :budget)");
    query.bindValue(":id", idSponsor);
    query.bindValue(":nom", nomEntreprise);
    query.bindValue(":contact", contact);
    query.bindValue(":statut", statut);
    query.bindValue(":type", typeSponsor);
    query.bindValue(":budget", budgetDt);

    if (!query.exec()) {
        // Repli si la colonne BUDGET_DT n'a pas pu être ajoutée par manque de droits DDL
        QSqlQuery fallback;
        fallback.prepare("INSERT INTO SPONSOR (IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR) "
                         "VALUES (:id, :nom, :contact, :statut, :type)");
        fallback.bindValue(":id", idSponsor);
        fallback.bindValue(":nom", nomEntreprise);
        fallback.bindValue(":contact", contact);
        fallback.bindValue(":statut", statut);
        fallback.bindValue(":type", typeSponsor);
        if (!fallback.exec()) {
            qDebug() << "Erreur INSERT SPONSOR:" << fallback.lastError().text();
            return false;
        }
    }
    return true;
}

bool SponsorManager::modifier() {
    initialiserColonnesMetiers();

    QSqlQuery query;
    query.prepare("UPDATE SPONSOR SET "
                  "NOM_ENTREPRISE = :nom, "
                  "COLUMN1 = :contact, "
                  "STATUT = :statut, "
                  "TYPE_SPONSOR = :type, "
                  "BUDGET_DT = :budget "
                  "WHERE IDSPONSOR = :id");
    query.bindValue(":id", idSponsor);
    query.bindValue(":nom", nomEntreprise);
    query.bindValue(":contact", contact);
    query.bindValue(":statut", statut);
    query.bindValue(":type", typeSponsor);
    query.bindValue(":budget", budgetDt);

    if (!query.exec()) {
        QSqlQuery fallback;
        fallback.prepare("UPDATE SPONSOR SET "
                         "NOM_ENTREPRISE = :nom, "
                         "COLUMN1 = :contact, "
                         "STATUT = :statut, "
                         "TYPE_SPONSOR = :type "
                         "WHERE IDSPONSOR = :id");
        fallback.bindValue(":id", idSponsor);
        fallback.bindValue(":nom", nomEntreprise);
        fallback.bindValue(":contact", contact);
        fallback.bindValue(":statut", statut);
        fallback.bindValue(":type", typeSponsor);
        if (!fallback.exec()) {
            qDebug() << "Erreur UPDATE SPONSOR:" << fallback.lastError().text();
            return false;
        }
        return fallback.numRowsAffected() > 0;
    }
    return query.numRowsAffected() > 0;
}

bool SponsorManager::supprimer(const QString &id) {
    QSqlQuery query;
    query.prepare("DELETE FROM SPONSOR WHERE IDSPONSOR = :id");
    query.bindValue(":id", id);

    if (!query.exec()) {
        qDebug() << "Erreur DELETE SPONSOR:" << query.lastError().text();
        return false;
    }
    return query.numRowsAffected() > 0;
}

static QString normaliserUidRfid(const QString &uid) {
    QString clean = uid.trimmed().toUpper();
    clean.remove(' ');
    clean.remove(':');
    clean.remove('-');
    return clean;
}

bool SponsorManager::initialiserColonnesRfid() {
    QSqlQuery test;
    if (test.exec("SELECT RFID_UID, DATE_SORTIE FROM SPONSOR WHERE 1=0")) {
        return true;
    }

    QSqlQuery q1;
    q1.exec("ALTER TABLE SPONSOR ADD (RFID_UID VARCHAR2(100))");
    QSqlQuery q2;
    q2.exec("ALTER TABLE SPONSOR ADD (DATE_SORTIE TIMESTAMP)");

    QSqlQuery verify;
    if (!verify.exec("SELECT RFID_UID, DATE_SORTIE FROM SPONSOR WHERE 1=0")) {
        qDebug() << "Colonnes RFID non disponibles:" << verify.lastError().text();
        return false;
    }
    return true;
}

bool SponsorManager::initialiserColonnesMetiers() {
    bool ok = true;

    QSqlQuery testBudget;
    if (!testBudget.exec("SELECT BUDGET_DT FROM SPONSOR WHERE 1=0")) {
        QSqlQuery alterBudget;
        alterBudget.exec("ALTER TABLE SPONSOR ADD (BUDGET_DT NUMBER(12,2))");
        QSqlQuery verifyBudget;
        if (!verifyBudget.exec("SELECT BUDGET_DT FROM SPONSOR WHERE 1=0")) {
            qDebug() << "Colonne BUDGET_DT non disponible:" << verifyBudget.lastError().text();
            ok = false;
        }
    }

    QSqlQuery testContrat;
    if (!testContrat.exec("SELECT HASH_SHA256 FROM CONTRATS_SCELLES WHERE 1=0")) {
        QSqlQuery createContrat;
        if (!createContrat.exec(
                "CREATE TABLE CONTRATS_SCELLES ("
                "HASH_SHA256 VARCHAR2(64) PRIMARY KEY, "
                "IDSPONSOR VARCHAR2(50), "
                "NOM_ENTREPRISE VARCHAR2(200), "
                "MONTANT NUMBER(12,2), "
                "TYPE_SPONSOR VARCHAR2(50), "
                "RFID_UID VARCHAR2(100), "
                "DATE_SIGNATURE VARCHAR2(40), "
                "STATUT_SCEAU VARCHAR2(30))")) {
            qDebug() << "Table CONTRATS_SCELLES non créée:" << createContrat.lastError().text();
            ok = false;
        }
    } else {
        // S'assurer que les colonnes étendues existent si la table vient d'une ancienne version
        QSqlQuery testExt;
        if (!testExt.exec("SELECT IDSPONSOR, NOM_ENTREPRISE, TYPE_SPONSOR, RFID_UID, STATUT_SCEAU "
                          "FROM CONTRATS_SCELLES WHERE 1=0")) {
            QSqlQuery a1; a1.exec("ALTER TABLE CONTRATS_SCELLES ADD (IDSPONSOR VARCHAR2(50))");
            QSqlQuery a2; a2.exec("ALTER TABLE CONTRATS_SCELLES ADD (NOM_ENTREPRISE VARCHAR2(200))");
            QSqlQuery a3; a3.exec("ALTER TABLE CONTRATS_SCELLES ADD (TYPE_SPONSOR VARCHAR2(50))");
            QSqlQuery a4; a4.exec("ALTER TABLE CONTRATS_SCELLES ADD (RFID_UID VARCHAR2(100))");
            QSqlQuery a5; a5.exec("ALTER TABLE CONTRATS_SCELLES ADD (STATUT_SCEAU VARCHAR2(30))");
        }
    }

    return ok;
}

bool SponsorManager::affecterCarteRfid(const QString &id, const QString &uid) {
    const QString cleanUid = normaliserUidRfid(uid);
    if (cleanUid.isEmpty() || id.trimmed().isEmpty()) {
        return false;
    }

    QSqlQuery clearOld;
    clearOld.prepare("UPDATE SPONSOR SET RFID_UID = NULL "
                     "WHERE UPPER(REPLACE(REPLACE(REPLACE(RFID_UID, ' ', ''), ':', ''), '-', '')) = :uid "
                     "AND IDSPONSOR <> :id");
    clearOld.bindValue(":uid", cleanUid);
    clearOld.bindValue(":id", id.trimmed());
    clearOld.exec();

    QSqlQuery query;
    query.prepare("UPDATE SPONSOR SET RFID_UID = :uid WHERE IDSPONSOR = :id");
    query.bindValue(":uid", cleanUid);
    query.bindValue(":id", id.trimmed());
    if (!query.exec()) {
        qDebug() << "Erreur affectation RFID:" << query.lastError().text();
        return false;
    }
    return query.numRowsAffected() != 0;
}

QString SponsorManager::trouverSponsorParRfid(const QString &uid) {
    const QString cleanUid = normaliserUidRfid(uid);
    if (cleanUid.isEmpty()) {
        return QString();
    }

    QSqlQuery query;
    query.prepare("SELECT IDSPONSOR FROM SPONSOR "
                  "WHERE UPPER(REPLACE(REPLACE(REPLACE(RFID_UID, ' ', ''), ':', ''), '-', '')) = :uid");
    query.bindValue(":uid", cleanUid);
    if (!query.exec() || !query.next()) {
        return QString();
    }
    return query.value(0).toString();
}

bool SponsorManager::enregistrerDateSortie(const QString &id, const QString &dateHeure) {
    QSqlQuery query;
    query.prepare("UPDATE SPONSOR SET DATE_SORTIE = TO_TIMESTAMP(:dt, 'YYYY-MM-DD HH24:MI:SS') WHERE IDSPONSOR = :id");
    query.bindValue(":dt", dateHeure);
    query.bindValue(":id", id.trimmed());
    if (!query.exec()) {
        qDebug() << "Erreur date sortie:" << query.lastError().text();
        return false;
    }
    return query.numRowsAffected() != 0;
}

bool SponsorManager::enregistrerHeureSortie(const QString &id, const QString &heure) {
    QSqlQuery query;
    query.prepare("UPDATE SPONSOR SET HEURE_SORTIE = :heure WHERE IDSPONSOR = :id");
    query.bindValue(":heure", heure);
    query.bindValue(":id", id);

    if (query.exec() && query.numRowsAffected() > 0) {
        return true;
    }

    QSqlQuery fallback;
    fallback.prepare("UPDATE SPONSOR SET STATUT = 'Inactif' WHERE IDSPONSOR = :id");
    fallback.bindValue(":id", id);
    if (!fallback.exec()) {
        qDebug() << "Erreur mise à jour sortie SPONSOR:" << fallback.lastError().text();
        return false;
    }
    return fallback.numRowsAffected() > 0;
}

QList<SponsorRecord> SponsorManager::lister(const QString &filtre, bool trier) {
    QList<SponsorRecord> liste;

    auto execSelect = [&](bool avecBudget, bool avecRfid) -> bool {
        QSqlQuery query;
        QString cols = "IDSPONSOR, NOM_ENTREPRISE, COLUMN1, STATUT, TYPE_SPONSOR";
        if (avecBudget) {
            cols += ", BUDGET_DT";
        }
        if (avecRfid) {
            cols += ", RFID_UID, TO_CHAR(DATE_SORTIE, 'YYYY-MM-DD HH24:MI:SS')";
        }

        QString sql = "SELECT " + cols + " FROM SPONSOR ";
        if (!filtre.trimmed().isEmpty()) {
            sql += "WHERE UPPER(IDSPONSOR) LIKE UPPER(:f) OR UPPER(NOM_ENTREPRISE) LIKE UPPER(:f) ";
        }
        sql += trier ? "ORDER BY NOM_ENTREPRISE ASC" : "ORDER BY IDSPONSOR ASC";

        query.prepare(sql);
        if (!filtre.trimmed().isEmpty()) {
            query.bindValue(":f", "%" + filtre.trimmed() + "%");
        }

        if (!query.exec()) {
            return false;
        }

        while (query.next()) {
            SponsorRecord r;
            int idx = 0;
            r.id = query.value(idx++).toString();
            r.nomEntreprise = query.value(idx++).toString();
            r.contact = query.value(idx++).toString();
            r.statut = query.value(idx++).toString();
            r.typeSponsor = query.value(idx++).toString();

            if (avecBudget) {
                const double b = query.value(idx++).toDouble();
                r.budgetDt = (b > 0.0) ? b : budgetParDefautPourType(r.typeSponsor);
            } else {
                r.budgetDt = budgetParDefautPourType(r.typeSponsor);
            }

            if (avecRfid) {
                r.rfidUid = query.value(idx++).toString();
                r.dateSortie = query.value(idx++).toString();
                r.heureSortie = r.dateSortie;
            }
            liste.append(r);
        }
        return true;
    };

    if (!execSelect(true, true)) {
        liste.clear();
        if (!execSelect(true, false)) {
            liste.clear();
            if (!execSelect(false, true)) {
                liste.clear();
                if (!execSelect(false, false)) {
                    qDebug() << "Erreur SELECT SPONSOR (toutes variantes échouées).";
                }
            }
        }
    }
    return liste;
}

QString SponsorManager::genererProchainId() {
    QSqlQuery query("SELECT IDSPONSOR FROM SPONSOR");
    int maxNum = 100;
    QRegularExpression rx("(\\d+)");

    while (query.next()) {
        QString id = query.value(0).toString();
        QRegularExpressionMatch match = rx.match(id);
        if (match.hasMatch()) {
            int val = match.captured(1).toInt();
            if (val > maxNum) maxNum = val;
        }
    }
    return QString("SPO-%1").arg(maxNum + 1, 3, 10, QChar('0'));
}

QMap<QString, int> SponsorManager::statistiquesParType() {
    QMap<QString, int> counts;
    counts["Gold"] = 0;
    counts["Silver"] = 0;
    counts["Bronze"] = 0;

    QSqlQuery query("SELECT TYPE_SPONSOR, COUNT(*) FROM SPONSOR GROUP BY TYPE_SPONSOR");
    while (query.next()) {
        QString type = query.value(0).toString().trimmed();
        int nb = query.value(1).toInt();
        if (type.compare("Gold", Qt::CaseInsensitive) == 0 || type.compare("Or", Qt::CaseInsensitive) == 0) {
            counts["Gold"] += nb;
        } else if (type.compare("Silver", Qt::CaseInsensitive) == 0 || type.compare("Argent", Qt::CaseInsensitive) == 0) {
            counts["Silver"] += nb;
        } else if (type.compare("Bronze", Qt::CaseInsensitive) == 0) {
            counts["Bronze"] += nb;
        }
    }
    return counts;
}

SponsorInsight SponsorManager::analyserSponsor(const SponsorRecord &rec,
                                               const QList<SponsorRecord> &tousLesSponsors) const {
    SponsorInsight insight;
    int score = 20;

    QString t = rec.typeSponsor.trimmed();
    if (t.compare("Gold", Qt::CaseInsensitive) == 0 || t.compare("Or", Qt::CaseInsensitive) == 0) {
        score += 45;
    } else if (t.compare("Silver", Qt::CaseInsensitive) == 0 || t.compare("Argent", Qt::CaseInsensitive) == 0) {
        score += 30;
    } else {
        score += 15;
    }

    if (rec.statut.compare("Actif", Qt::CaseInsensitive) == 0) {
        score += 25;
    } else {
        score -= 10;
    }

    if (!rec.contact.trimmed().isEmpty() && rec.contact.trimmed().size() >= 3) {
        score += 10;
    }

    int occurrencesNom = 0;
    for (const auto &other : tousLesSponsors) {
        if (other.nomEntreprise.trimmed().compare(rec.nomEntreprise.trimmed(), Qt::CaseInsensitive) == 0) {
            occurrencesNom++;
        }
    }
    insight.risqueDoublon = (occurrencesNom > 1);
    if (insight.risqueDoublon) {
        score -= 10;
    }

    insight.scoreFiabilite = qBound(0, score, 100);

    if (insight.scoreFiabilite >= 75) {
        insight.priorite = "Haute";
        insight.recommandationAction = "Valider pack premium & envoyer contrat";
    } else if (insight.scoreFiabilite >= 45) {
        insight.priorite = "Moyenne";
        insight.recommandationAction = "Planifier suivi contact & proposition pack";
    } else {
        insight.priorite = "Basse";
        insight.recommandationAction = "Relancer statut / vérifier coordonnées";
    }

    if (insight.risqueDoublon) {
        insight.recommandationAction += " [Doublon détecté]";
    }

    return insight;
}

QString SponsorManager::packPourBudget(int budgetDt) {
    if (budgetDt >= 5000) {
        return "PACK GOLD ★★★";
    } else if (budgetDt >= 2500) {
        return "PACK SILVER ★★";
    }
    return "PACK BRONZE ★";
}

bool SponsorManager::exporterContratPdf(const QString &cheminFichier,
                                        const SponsorRecord &sponsor,
                                        int budgetDt,
                                        const QString &packRecommande) const {
    QPrinter printer(QPrinter::PrinterResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(cheminFichier);

    QString html = QString(
                       "<html><body style='font-family: Segoe UI, Arial, sans-serif; color: #1E293B; padding: 24px;'>"
                       "<h1 style='color: #4F46E5; margin-bottom: 4px;'>HACKNOVA — Contrat de Sponsoring</h1>"
                       "<p style='color: #64748B; margin-top: 0;'>Document généré automatiquement depuis Smart Pack Builder</p>"
                       "<hr style='border: 1px solid #E2E8F0;'/>"
                       "<h3>Informations du Sponsor</h3>"
                       "<p><b>ID Sponsor :</b> %1<br/>"
                       "<b>Entreprise :</b> %2<br/>"
                       "<b>Contact :</b> %3<br/>"
                       "<b>Statut actuel :</b> %4<br/>"
                       "<b>Type sponsor :</b> %5</p>"
                       "<h3>Offre & Budget</h3>"
                       "<p><b>Budget estimé :</b> %6 DT<br/>"
                       "<b>Pack recommandé :</b> %7</p>"
                       "<p style='margin-top: 30px; font-size: 12px; color: #475569;'>"
                       "Ce document atteste de la proposition de partenariat dans le cadre de l'événement HACKNOVA.</p>"
                       "</body></html>")
                       .arg(sponsor.id.toHtmlEscaped(),
                            sponsor.nomEntreprise.toHtmlEscaped(),
                            sponsor.contact.toHtmlEscaped(),
                            sponsor.statut.toHtmlEscaped(),
                            sponsor.typeSponsor.toHtmlEscaped())
                       .arg(budgetDt)
                       .arg(packRecommande.toHtmlEscaped());

    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&printer);
    return true;
}
