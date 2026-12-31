#include "contratscelle.h"
#include "sponsorportailqr.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QPrinter>
#include <QSqlError>
#include <QSqlQuery>
#include <QTextDocument>
#include <QUrl>
#include <QVariant>

bool ContratScelle::scellerEtExporterPDF(const SponsorRecord &sponsor,
                                         double montantEngagement,
                                         const QImage &signature,
                                         const SponsorPortailQR &portail,
                                         const QString &cheminPdf,
                                         QString &hashGenereOut,
                                         QString *erreurSqlOut)
{
    SponsorManager mgr;
    mgr.initialiserColonnesMetiers();

    const QString horodatage = QDateTime::currentDateTime().toString(Qt::ISODate);
    const QString donneesASceller = QString("%1|%2|%3|%4|%5|%6")
                                        .arg(sponsor.id.trimmed())
                                        .arg(sponsor.nomEntreprise.trimmed())
                                        .arg(montantEngagement, 0, 'f', 2)
                                        .arg(sponsor.typeSponsor.trimmed())
                                        .arg(sponsor.rfidUid.trimmed())
                                        .arg(horodatage);

    hashGenereOut = QString::fromLatin1(
        QCryptographicHash::hash(donneesASceller.toUtf8(), QCryptographicHash::Sha256).toHex());

    QSqlQuery q;
    q.prepare("INSERT INTO CONTRATS_SCELLES "
              "(HASH_SHA256, IDSPONSOR, NOM_ENTREPRISE, MONTANT, TYPE_SPONSOR, RFID_UID, DATE_SIGNATURE, STATUT_SCEAU) "
              "VALUES (:h, :id, :nom, :m, :type, :rfid, :d, :statut)");
    q.bindValue(":h", hashGenereOut);
    q.bindValue(":id", sponsor.id);
    q.bindValue(":nom", sponsor.nomEntreprise);
    q.bindValue(":m", montantEngagement);
    q.bindValue(":type", sponsor.typeSponsor);
    q.bindValue(":rfid", sponsor.rfidUid);
    q.bindValue(":d", horodatage);
    q.bindValue(":statut", QStringLiteral("SCELLÉ"));

    if (!q.exec()) {
        // Repli sur schéma réduit si table préexistante sans colonnes étendues
        QSqlQuery qOld;
        qOld.prepare("INSERT INTO CONTRATS_SCELLES (HASH_SHA256, ID_SPONSOR, NOM_SPONSOR, MONTANT, DATE_SIGNATURE) "
                     "VALUES (:h, :id, :nom, :m, :d)");
        qOld.bindValue(":h", hashGenereOut);
        qOld.bindValue(":id", sponsor.id);
        qOld.bindValue(":nom", sponsor.nomEntreprise);
        qOld.bindValue(":m", montantEngagement);
        qOld.bindValue(":d", horodatage);
        if (!qOld.exec()) {
            if (erreurSqlOut)
                *erreurSqlOut = q.lastError().text() + " / " + qOld.lastError().text();
            return false;
        }
    }

    const QImage qrVerification = SponsorPortailQR::genererQRCodeImage(
        portail.urlVerificationContrat(hashGenereOut), 170);

    QTextDocument doc;
    doc.addResource(QTextDocument::ImageResource, QUrl("mydata://signature.png"), QVariant(signature));
    doc.addResource(QTextDocument::ImageResource, QUrl("mydata://qr.png"), QVariant(qrVerification));

    const QString packLabel = SponsorManager::packPourBudget(qRound(montantEngagement));
    const QString rfidLabel = sponsor.rfidUid.trimmed().isEmpty()
        ? QStringLiteral("Non affectée")
        : sponsor.rfidUid.trimmed();

    const QString html = QString(
                             "<html><body style='font-family:Segoe UI, Arial, sans-serif; color:#0f172a; padding:20px;'>"
                             "<h1 style='color:#1e3a8a; margin-bottom:4px;'>HACKNOVA — CONTRAT &amp; PASS SPONSOR SCELLÉ</h1>"
                             "<p style='color:#475569; margin-top:0;'>Certificat cryptographique SHA-256 + Liaison RFID</p>"
                             "<hr style='border:1px solid #cbd5e1;'>"
                             "<table width='100%' cellpadding='6' style='background:#f8fafc; border:1px solid #e2e8f0;'>"
                             "<tr><td><b>ID Sponsor :</b> %1</td><td><b>Entreprise :</b> %2</td></tr>"
                             "<tr><td><b>Pack / Type :</b> %3 (%4)</td><td><b>Budget engagé :</b> %5 DT</td></tr>"
                             "<tr><td><b>Badge RFID lié :</b> %6</td><td><b>Date de signature :</b> %7</td></tr>"
                             "</table>"
                             "<p style='margin-top:14px;'>Ce document est protégé par un sceau cryptographique SHA-256 enregistré en base Oracle. "
                             "Scannez le QR code ci-dessous avec votre téléphone pour vérifier son authenticité et le statut RFID en temps réel.</p>"
                             "<br>"
                             "<table width='100%'><tr>"
                             "<td width='55%' valign='top'>"
                             "  <p><b>Signature manuscrite du responsable :</b></p>"
                             "  <img src='mydata://signature.png' width='230'/>"
                             "</td>"
                             "<td width='45%' align='right' valign='top'>"
                             "  <p><b>QR de vérification mobile :</b></p>"
                             "  <img src='mydata://qr.png' width='140'/>"
                             "</td>"
                             "</tr></table>"
                             "<hr style='border:1px solid #cbd5e1;'>"
                             "<p style='font-size:8pt; color:#475569; font-family:monospace;'>Sceau SHA-256 : %8</p>"
                             "</body></html>")
                             .arg(sponsor.id.toHtmlEscaped(),
                                  sponsor.nomEntreprise.toHtmlEscaped(),
                                  sponsor.typeSponsor.toHtmlEscaped(),
                                  packLabel.toHtmlEscaped())
                             .arg(montantEngagement, 0, 'f', 2)
                             .arg(rfidLabel.toHtmlEscaped(),
                                  horodatage.toHtmlEscaped(),
                                  hashGenereOut.toHtmlEscaped());

    QPrinter printer(QPrinter::PrinterResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(cheminPdf);

    doc.setHtml(html);
    doc.print(&printer);
    return true;
}

QList<ContratScelleInfo> ContratScelle::listerContrats(QString *erreurSqlOut)
{
    QList<ContratScelleInfo> liste;
    QSqlQuery q;
    if (!q.exec("SELECT HASH_SHA256, IDSPONSOR, NOM_ENTREPRISE, MONTANT, TYPE_SPONSOR, RFID_UID, DATE_SIGNATURE, STATUT_SCEAU "
                "FROM CONTRATS_SCELLES ORDER BY DATE_SIGNATURE DESC")) {
        if (erreurSqlOut)
            *erreurSqlOut = q.lastError().text();
        return liste;
    }

    while (q.next()) {
        ContratScelleInfo c;
        c.hashSha256 = q.value(0).toString();
        c.idSponsor = q.value(1).toString();
        c.nomEntreprise = q.value(2).toString();
        c.montant = q.value(3).toDouble();
        c.typeSponsor = q.value(4).toString();
        c.rfidUid = q.value(5).toString();
        c.dateSignature = q.value(6).toString();
        c.statutSceau = q.value(7).toString();
        liste.append(c);
    }
    return liste;
}
